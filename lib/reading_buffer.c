/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Reading Buffer: an FCB on the reading_buffer_partition. Each FCB entry is
 * one stored Reading in the record format below.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fcb.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>

#include <app/reading_buffer.h>

LOG_MODULE_REGISTER(reading_buffer, LOG_LEVEL_INF);

#define READING_BUFFER_ID PARTITION_ID(reading_buffer_partition)

/*
 * "RBF2". A different record format needs a new magic: fcb_init() checks only
 * the magic, not f_version, and a sector with another magic counts as foreign
 * data, which reading_buffer_init() erases.
 */
#define READING_BUFFER_MAGIC 0x52424632
#define RECORD_VERSION       2

/* A stored Reading on flash: little-endian, no padding. */
struct record {
	uint8_t boot_epoch[4];
	uint8_t sequence[4];
	uint8_t timestamp[8];
	uint8_t centi_celsius[MEASURING_POINT_COUNT][2];
	uint8_t valid_mask;
} __packed;

static struct flash_sector sectors[CONFIG_APP_READING_BUFFER_MAX_SECTORS];
static struct fcb fcb;
static K_MUTEX_DEFINE(lock);

/* Set by a successful reading_buffer_init(); until then every call fails. */
static bool mounted;

struct reading_id {
	uint32_t boot_epoch;
	uint32_t sequence;
};

static uint32_t boot_epoch;
static uint32_t next_sequence;

/* The delivery cursor: the newest Delivered Reading. */
static struct reading_id delivered;

/*
 * Where the search for the oldest undelivered Reading goes on from: every
 * entry up to and including this one is Delivered (or not a stored Reading),
 * so a drain reads each entry only a couple of times instead of scanning
 * from the oldest on every call. fe_sector NULL: start at the oldest entry.
 */
static struct fcb_entry scan_from;

/* Kept in settings: the newest boot epoch and the delivery cursor. */
#define SETTINGS_SUBTREE "reading_buffer"
static uint32_t saved_epoch;

static int reading_buffer_settings_set(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	const char *next;
	ssize_t n;

	if (settings_name_steq(key, "epoch", &next) && next == NULL) {
		if (len != sizeof(saved_epoch)) {
			return -EINVAL;
		}
		n = read_cb(cb_arg, &saved_epoch, sizeof(saved_epoch));
	} else if (settings_name_steq(key, "cursor", &next) && next == NULL) {
		if (len != sizeof(delivered)) {
			return -EINVAL;
		}
		n = read_cb(cb_arg, &delivered, sizeof(delivered));
	} else {
		return -ENOENT;
	}
	return (n < 0) ? (int)n : 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(reading_buffer, SETTINGS_SUBTREE, NULL,
			       reading_buffer_settings_set, NULL, NULL);

static bool is_delivered(const struct stored_reading *s)
{
	return s->boot_epoch < delivered.boot_epoch ||
	       (s->boot_epoch == delivered.boot_epoch && s->sequence <= delivered.sequence);
}

static void encode(const struct stored_reading *s, struct record *rec)
{
	sys_put_le32(s->boot_epoch, rec->boot_epoch);
	sys_put_le32(s->sequence, rec->sequence);
	sys_put_le64((uint64_t)s->reading.timestamp, rec->timestamp);
	rec->valid_mask = 0;
	for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
		const struct measuring_point_temperature *t = &s->reading.temperatures[i];

		sys_put_le16((uint16_t)t->centi_celsius, rec->centi_celsius[i]);
		if (t->valid) {
			rec->valid_mask |= BIT(i);
		}
	}
}

static void decode(const struct record *rec, struct stored_reading *s)
{
	s->boot_epoch = sys_get_le32(rec->boot_epoch);
	s->sequence = sys_get_le32(rec->sequence);
	s->reading.timestamp = (int64_t)sys_get_le64(rec->timestamp);
	for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
		struct measuring_point_temperature *t = &s->reading.temperatures[i];

		t->valid = (rec->valid_mask & BIT(i)) != 0;
		t->centi_celsius = t->valid ? (int16_t)sys_get_le16(rec->centi_celsius[i]) : 0;
	}
}

/* Read the entry at loc; -EBADMSG if it is not a record of this format. */
static int read_entry(struct fcb_entry *loc, struct stored_reading *s)
{
	struct record rec;
	int rc;

	if (loc->fe_data_len != sizeof(rec)) {
		return -EBADMSG;
	}
	rc = fcb_flash_read(&fcb, loc->fe_sector, loc->fe_data_off, &rec, sizeof(rec));
	if (rc != 0) {
		return rc;
	}
	decode(&rec, s);
	return 0;
}

/* The newest stored Reading; false if the Reading Buffer is empty. */
static bool find_newest(struct stored_reading *newest)
{
	struct fcb_entry loc = {0};
	struct stored_reading s;
	bool found = false;

	while (fcb_getnext(&fcb, &loc) == 0) {
		if (read_entry(&loc, &s) == 0) {
			*newest = s;
			found = true;
		}
	}
	return found;
}

static int load_settings(void)
{
	int rc;

	saved_epoch = 0;
	delivered = (struct reading_id){0};

	rc = settings_subsys_init();
	if (rc == 0) {
		rc = settings_load_subtree(SETTINGS_SUBTREE);
	}
	if (rc != 0) {
		LOG_ERR("loading settings failed (%d)", rc);
	}
	return rc;
}

/* Go on from the newest stored Reading, or restart the sequence in a new boot epoch. */
static int resume_sequence(void)
{
	struct stored_reading newest;

	if (find_newest(&newest) && newest.boot_epoch >= saved_epoch) {
		boot_epoch = newest.boot_epoch;
		next_sequence = newest.sequence + 1;
	} else {
		boot_epoch = saved_epoch + 1;
		next_sequence = 1;
	}

	LOG_INF("boot epoch %u, next sequence number %u", boot_epoch, next_sequence);

	if (boot_epoch == saved_epoch) {
		return 0;
	}
	saved_epoch = boot_epoch;
	return settings_save_one(SETTINGS_SUBTREE "/epoch", &saved_epoch, sizeof(saved_epoch));
}

static int wipe_and_mount(void)
{
	const struct flash_area *fa;
	int rc;

	rc = flash_area_open(READING_BUFFER_ID, &fa);
	if (rc != 0) {
		return rc;
	}
	rc = flash_area_erase(fa, 0, fa->fa_size);
	flash_area_close(fa);
	if (rc != 0) {
		return rc;
	}

	return fcb_init(READING_BUFFER_ID, &fcb);
}

int reading_buffer_init(void)
{
	uint32_t sector_cnt = ARRAY_SIZE(sectors);
	int rc;

	k_mutex_lock(&lock, K_FOREVER);

	mounted = false;
	rc = load_settings();
	if (rc != 0) {
		goto out;
	}

	rc = flash_area_get_sectors(READING_BUFFER_ID, &sector_cnt, sectors);
	if (rc != 0) {
		LOG_ERR("reading the partition's sectors failed (%d)", rc);
		goto out;
	}

	memset(&fcb, 0, sizeof(fcb));
	fcb.f_magic = READING_BUFFER_MAGIC;
	fcb.f_version = RECORD_VERSION;
	fcb.f_sector_cnt = (uint16_t)sector_cnt;
	fcb.f_scratch_cnt = 0;
	fcb.f_sectors = sectors;

	rc = fcb_init(READING_BUFFER_ID, &fcb);
	if (rc == -ENOMSG) {
		/*
		 * A sector that is neither erased nor ours: data from an older
		 * partition table or a torn sector header. Start empty rather
		 * than never store a Reading again.
		 */
		LOG_WRN("foreign data in the Reading Buffer partition: erasing it");
		rc = wipe_and_mount();
	}
	if (rc != 0) {
		LOG_ERR("mounting the FCB failed (%d)", rc);
		goto out;
	}

	scan_from = (struct fcb_entry){0};

	rc = resume_sequence();
	if (rc != 0) {
		LOG_ERR("saving the boot epoch failed (%d)", rc);
	}

out:
	mounted = (rc == 0);
	k_mutex_unlock(&lock);
	return rc;
}

int reading_buffer_append(const struct reading *r, struct stored_reading *stored)
{
	struct stored_reading s = {.reading = *r};
	struct fcb_entry loc;
	struct record rec;
	int rc;

	k_mutex_lock(&lock, K_FOREVER);

	if (!mounted) {
		rc = -ENODEV;
		goto out;
	}

	s.boot_epoch = boot_epoch;
	s.sequence = next_sequence;
	encode(&s, &rec);

	rc = fcb_append(&fcb, sizeof(rec), &loc);
	if (rc == -ENOSPC) {
		/* Full: drop the sector with the oldest Readings and go on. */
		if (scan_from.fe_sector == fcb.f_oldest) {
			scan_from = (struct fcb_entry){0};
		}
		rc = fcb_rotate(&fcb);
		if (rc == 0) {
			rc = fcb_append(&fcb, sizeof(rec), &loc);
		}
	}
	if (rc == 0) {
		rc = fcb_flash_write(&fcb, loc.fe_sector, loc.fe_data_off, &rec, sizeof(rec));
	}
	if (rc == 0) {
		rc = fcb_append_finish(&fcb, &loc);
	}
	if (rc != 0) {
		LOG_ERR("storing Reading %u failed (%d)", s.sequence, rc);
		goto out;
	}

	next_sequence++;
	if (stored != NULL) {
		*stored = s;
	}

out:
	k_mutex_unlock(&lock);
	return rc;
}

int reading_buffer_oldest_undelivered(struct stored_reading *out)
{
	struct fcb_entry loc;
	int rc;

	k_mutex_lock(&lock, K_FOREVER);

	rc = mounted ? -ENOENT : -ENODEV;
	loc = scan_from;
	while (mounted && fcb_getnext(&fcb, &loc) == 0) {
		if (read_entry(&loc, out) == 0 && !is_delivered(out)) {
			rc = 0;
			break;
		}
		scan_from = loc;
	}

	k_mutex_unlock(&lock);
	return rc;
}

int reading_buffer_mark_delivered(const struct stored_reading *stored)
{
	struct reading_id cursor = {stored->boot_epoch, stored->sequence};
	int rc;

	k_mutex_lock(&lock, K_FOREVER);
	if (!mounted) {
		rc = -ENODEV;
	} else {
		rc = settings_save_one(SETTINGS_SUBTREE "/cursor", &cursor, sizeof(cursor));
		if (rc == 0) {
			delivered = cursor;
		} else {
			LOG_ERR("saving the delivery cursor failed (%d)", rc);
		}
	}
	k_mutex_unlock(&lock);
	return rc;
}

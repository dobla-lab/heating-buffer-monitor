/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_READING_BUFFER_H_
#define APP_READING_BUFFER_H_

#include <stdint.h>

#include <zephyr/zbus/zbus.h>

#include <app/reading.h>

/*
 * The Reading Buffer: the Readings held on flash (an FCB on the
 * reading_buffer_partition) that are not yet Delivered. When it is full the
 * oldest Readings are overwritten (ADR-0001).
 *
 * Each stored Reading gets a boot epoch and a sequence number; together they
 * identify it for the Webapp's dedup (ADR-0002). The sequence number goes on
 * from the newest stored Reading after a restart; when the Reading Buffer is
 * empty at init it restarts at 1 and the boot epoch goes up by one. The boot
 * epoch and the delivery cursor (the newest Delivered Reading) are kept in
 * settings.
 *
 * All functions are thread-safe. Until reading_buffer_init() has succeeded,
 * the others fail with -ENODEV.
 */

struct stored_reading {
	uint32_t boot_epoch;
	uint32_t sequence;
	struct reading reading;
};

/* The storage task publishes each Reading on this channel once it is stored. */
ZBUS_CHAN_DECLARE(reading_stored);

/*
 * Mount the Reading Buffer and load its settings. A partition holding foreign
 * data is erased first.
 */
int reading_buffer_init(void);

/* Store a Reading; stored (optional) receives it with its boot epoch and sequence number. */
int reading_buffer_append(const struct reading *r, struct stored_reading *stored);

/* The oldest Reading that is not yet Delivered; -ENOENT if there is none. */
int reading_buffer_oldest_undelivered(struct stored_reading *out);

/* Mark a Reading, and every older one, as Delivered. */
int reading_buffer_mark_delivered(const struct stored_reading *stored);

#endif /* APP_READING_BUFFER_H_ */

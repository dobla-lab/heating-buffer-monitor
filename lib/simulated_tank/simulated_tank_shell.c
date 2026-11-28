/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Shell commands for the Simulated Tank:
 *   tank set <position> <°C>     set a temperature once
 *   tank fail <position> [off]   keep a Measuring Point failed until "off"
 */

#include <ctype.h>
#include <errno.h>
#include <string.h>

#include <zephyr/shell/shell.h>

#include <app/simulated_tank.h>

static int parse_position(const struct shell *sh, const char *name,
			  enum measuring_point_position *position)
{
	for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
		if (strcmp(name, measuring_point_name(i)) == 0) {
			*position = i;
			return 0;
		}
	}

	shell_error(sh, "unknown position '%s': use top, middle or bottom", name);
	return -EINVAL;
}

/* "50", "-3.5", "41.25" → hundredths of a degree. At most two decimals. */
static int parse_centi_celsius(const char *text, int16_t *centi_celsius)
{
	const char *p = text;
	bool negative = false;
	int32_t value = 0;
	int decimals = -1;

	if (*p == '-' || *p == '+') {
		negative = (*p == '-');
		p++;
	}
	if (!isdigit((unsigned char)*p)) {
		return -EINVAL;
	}

	for (; *p != '\0'; p++) {
		if (*p == '.' && decimals < 0) {
			decimals = 0;
			continue;
		}
		if (!isdigit((unsigned char)*p) || decimals == 2) {
			return -EINVAL;
		}
		value = value * 10 + (*p - '0');
		if (decimals >= 0) {
			decimals++;
		}
		if (value > INT16_MAX) {
			return -ERANGE;
		}
	}

	for (int d = (decimals < 0) ? 0 : decimals; d < 2; d++) {
		value *= 10;
	}
	if (value > INT16_MAX) {
		return -ERANGE;
	}

	*centi_celsius = (int16_t)(negative ? -value : value);
	return 0;
}

static int cmd_tank_set(const struct shell *sh, size_t argc, char **argv)
{
	enum measuring_point_position position;
	int16_t centi_celsius;
	int rc;

	ARG_UNUSED(argc);

	rc = parse_position(sh, argv[1], &position);
	if (rc != 0) {
		return rc;
	}

	rc = parse_centi_celsius(argv[2], &centi_celsius);
	if (rc != 0) {
		shell_error(sh, "invalid temperature '%s': use °C, e.g. 50 or 41.25", argv[2]);
		return rc;
	}

	return simulated_tank_set(position, centi_celsius);
}

static int cmd_tank_fail(const struct shell *sh, size_t argc, char **argv)
{
	enum measuring_point_position position;
	bool failed = true;
	int rc;

	rc = parse_position(sh, argv[1], &position);
	if (rc != 0) {
		return rc;
	}

	if (argc == 3) {
		if (strcmp(argv[2], "off") != 0) {
			shell_error(sh, "expected 'off', got '%s'", argv[2]);
			return -EINVAL;
		}
		failed = false;
	}

	rc = simulated_tank_fail(position, failed);
	if (rc == 0) {
		shell_print(sh, "%s %s", argv[1], failed ? "failed" : "back");
	}
	return rc;
}

SHELL_STATIC_SUBCMD_SET_CREATE(tank_cmds,
	SHELL_CMD_ARG(set, NULL, "Set a temperature once: set <top|middle|bottom> <°C>",
		      cmd_tank_set, 3, 0),
	SHELL_CMD_ARG(fail, NULL,
		      "Fail a Measuring Point until switched off: fail <top|middle|bottom> [off]",
		      cmd_tank_fail, 2, 1),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(tank, &tank_cmds, "Simulated Tank", NULL);

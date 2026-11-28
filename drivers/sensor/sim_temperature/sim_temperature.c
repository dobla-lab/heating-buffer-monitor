/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * heating,sim-temperature: the Simulation's temperature sensor. It offers the
 * classic sensor API like the DS18B20 and asks the Simulated Tank for the
 * temperature at its Measuring Point.
 */

#define DT_DRV_COMPAT heating_sim_temperature

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/sensor.h>

#include <app/simulated_tank.h>

struct sim_temperature_config {
	enum measuring_point_position position;
};

struct sim_temperature_data {
	int16_t centi_celsius;
	bool fetched;
};

static int sim_temperature_sample_fetch(const struct device *dev, enum sensor_channel chan)
{
	const struct sim_temperature_config *config = dev->config;
	struct sim_temperature_data *data = dev->data;
	int rc;

	if (chan != SENSOR_CHAN_ALL && chan != SENSOR_CHAN_AMBIENT_TEMP) {
		return -ENOTSUP;
	}

	rc = simulated_tank_temperature(config->position, &data->centi_celsius);
	data->fetched = (rc == 0);

	return rc;
}

static int sim_temperature_channel_get(const struct device *dev, enum sensor_channel chan,
				       struct sensor_value *val)
{
	const struct sim_temperature_data *data = dev->data;

	if (chan != SENSOR_CHAN_AMBIENT_TEMP) {
		return -ENOTSUP;
	}
	if (!data->fetched) {
		return -ENODATA;
	}

	return sensor_value_from_milli(val, (int64_t)data->centi_celsius * 10);
}

static DEVICE_API(sensor, sim_temperature_api) = {
	.sample_fetch = sim_temperature_sample_fetch,
	.channel_get = sim_temperature_channel_get,
};

/*
 * An instance's position is that of the heating,measuring-point node whose
 * `sensor` references it, so the position is configured in one place only.
 */
#define IS_REFERENCED_BY(mp, node) (DT_DEP_ORD(DT_PHANDLE(mp, sensor)) == DT_DEP_ORD(node))
#define REFERENCES(mp, node)       +IS_REFERENCED_BY(mp, node)
#define POSITION_IF_REFERENCES(mp, node)                                                           \
	+(IS_REFERENCED_BY(mp, node) ? DT_ENUM_IDX(mp, position) : 0)

#define REFERENCE_COUNT(node)                                                                      \
	(0 DT_FOREACH_STATUS_OKAY_VARGS(heating_measuring_point, REFERENCES, node))
#define POSITION_OF(node)                                                                          \
	(0 DT_FOREACH_STATUS_OKAY_VARGS(heating_measuring_point, POSITION_IF_REFERENCES, node))

#define SIM_TEMPERATURE_DEFINE(inst)                                                               \
	BUILD_ASSERT(REFERENCE_COUNT(DT_DRV_INST(inst)) == 1,                                      \
		     "exactly one heating,measuring-point must reference " DT_NODE_PATH(           \
			     DT_DRV_INST(inst)));                                                  \
                                                                                                   \
	static const struct sim_temperature_config sim_temperature_config_##inst = {               \
		.position = POSITION_OF(DT_DRV_INST(inst)),                                        \
	};                                                                                         \
	static struct sim_temperature_data sim_temperature_data_##inst;                            \
                                                                                                   \
	SENSOR_DEVICE_DT_INST_DEFINE(inst, NULL, NULL, &sim_temperature_data_##inst,               \
				     &sim_temperature_config_##inst, POST_KERNEL,                  \
				     CONFIG_SENSOR_INIT_PRIORITY, &sim_temperature_api);

DT_INST_FOREACH_STATUS_OKAY(SIM_TEMPERATURE_DEFINE)

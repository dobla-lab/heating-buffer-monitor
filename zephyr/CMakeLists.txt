# SPDX-License-Identifier: Apache-2.0
#
# CMake of the heating_buffer_monitor Zephyr module (zephyr/module.yml).

set(HBM_DIR ${CMAKE_CURRENT_LIST_DIR}/..)

zephyr_include_directories(${HBM_DIR}/include)

if(CONFIG_SIMULATED_TANK AND NOT CONFIG_ARCH_POSIX)
  message(FATAL_ERROR
    "The Simulated Tank exists only in the Simulation (native_sim), "
    "but CONFIG_SIMULATED_TANK is enabled for ${BOARD}.")
endif()

if(CONFIG_APP_SENSOR_TASK OR CONFIG_APP_STORAGE_TASK)
  zephyr_library_named(app_channels)
  zephyr_library_sources(${HBM_DIR}/lib/channels.c)
endif()

if(CONFIG_APP_SENSOR_TASK)
  zephyr_library_named(app_sensor_task)
  zephyr_library_sources(${HBM_DIR}/lib/sensor_task.c)
endif()

if(CONFIG_APP_WALL_CLOCK)
  zephyr_library_named(app_wall_clock)
  zephyr_library_sources(${HBM_DIR}/lib/wall_clock.c)
  zephyr_library_sources_ifdef(CONFIG_APP_WALL_CLOCK_SNTP ${HBM_DIR}/lib/wall_clock_sntp.c)
endif()

if(CONFIG_APP_READING_BUFFER)
  zephyr_library_named(app_reading_buffer)
  zephyr_library_sources(${HBM_DIR}/lib/reading_buffer.c)
endif()

if(CONFIG_APP_STORAGE_TASK)
  zephyr_library_named(app_storage_task)
  zephyr_library_sources(${HBM_DIR}/lib/storage_task.c)
endif()

if(CONFIG_APP_READING_MESSAGE)
  zephyr_library_named(app_reading_message)
  zephyr_library_sources(${HBM_DIR}/lib/reading_message.c)
endif()

if(CONFIG_APP_MQTT_SENDER)
  zephyr_library_named(app_mqtt_sender)
  zephyr_library_sources(${HBM_DIR}/lib/mqtt_sender.c)
endif()

if(CONFIG_SIMULATED_TANK)
  zephyr_library_named(simulated_tank)
  zephyr_library_sources(${HBM_DIR}/lib/simulated_tank/simulated_tank.c)
  zephyr_library_sources_ifdef(CONFIG_SIMULATED_TANK_SHELL
    ${HBM_DIR}/lib/simulated_tank/simulated_tank_shell.c)
endif()

if(CONFIG_SIM_TEMPERATURE)
  zephyr_library_named(sim_temperature)
  zephyr_library_sources(${HBM_DIR}/drivers/sensor/sim_temperature/sim_temperature.c)
endif()

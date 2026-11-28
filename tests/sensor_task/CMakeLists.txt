# SPDX-License-Identifier: Apache-2.0
#
# The sensor task on native_sim, fed by the Simulated Tank through the
# Simulation's Measuring Points (the app's board overlay).

cmake_minimum_required(VERSION 3.28.0)

set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_LIST_DIR}/../../boards/native_sim_native_64.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sensor_task_test)

target_sources(app PRIVATE src/main.c)

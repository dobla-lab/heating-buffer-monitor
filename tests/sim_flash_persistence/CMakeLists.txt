# SPDX-License-Identifier: Apache-2.0
#
# Manual check for ADR-0003: does the native_sim flash simulator keep
# flash.bin across launches? Run the binary twice in the same directory.

cmake_minimum_required(VERSION 3.28.0)

set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_LIST_DIR}/../../boards/native_sim_native_64.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sim_flash_persistence)

target_sources(app PRIVATE src/main.c)

# SPDX-License-Identifier: Apache-2.0
#
# The Reading Buffer on native_sim's simulated flash. The test's board overlay
# shrinks the reading_buffer_partition to four sectors, so it wraps quickly.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(reading_buffer_test)

target_sources(app PRIVATE src/main.c)

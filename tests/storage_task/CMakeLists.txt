# SPDX-License-Identifier: Apache-2.0
#
# The storage task on native_sim: Readings published on `reading` are stored in
# the Reading Buffer and announced on `reading_stored`. No Measuring Points, so
# no sensor task: the test publishes the Readings itself.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(storage_task_test)

target_sources(app PRIVATE src/main.c)

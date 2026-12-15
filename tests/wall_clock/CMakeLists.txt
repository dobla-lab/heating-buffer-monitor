# SPDX-License-Identifier: Apache-2.0
#
# The wall clock on native_sim, with a fake time source in place of SNTP.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(wall_clock_test)

target_sources(app PRIVATE src/main.c)

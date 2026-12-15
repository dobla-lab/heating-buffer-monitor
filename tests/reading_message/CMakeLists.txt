# SPDX-License-Identifier: Apache-2.0
#
# The MQTT message of a stored Reading: device id, topic and JSON payload.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(reading_message_test)

target_sources(app PRIVATE src/main.c)

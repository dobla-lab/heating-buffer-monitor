# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

# Local, uncommitted Wi-Fi/Broker settings (see secrets.conf.example).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/secrets.conf)
  list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/secrets.conf)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(heating_buffer_monitor)

target_sources(app PRIVATE src/main.c)

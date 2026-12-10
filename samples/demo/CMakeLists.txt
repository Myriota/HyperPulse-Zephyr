# Copyright (c) 2024-2026, Myriota Pty Ltd, All Rights Reserved

cmake_minimum_required(VERSION 3.20.0)

set(HYPERPULSE_MODULE_PATH
    ${CMAKE_CURRENT_LIST_DIR}/../..
    CACHE PATH "Path to HyperPulse Module")

list(APPEND EXTRA_CONF_FILE ${HYPERPULSE_MODULE_PATH}/lib/config/nrf91_soc.conf)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(demo)

# Application sources
file(
  GLOB
  app_sources
  src/configuration.c
  src/hardware_controls.c
  src/lib_error.c
  src/location_service.c
  src/main.c
  src/modem.c
  src/modem_urc.c
  src/periodic_uplink.c)
target_sources(app PRIVATE ${app_sources})

include_directories(include)

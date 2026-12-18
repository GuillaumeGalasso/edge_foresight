# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Integration tests: the device firmware itself (app/), built for native_sim with
# the options of each scenario (testcase.yaml) and checked on its console output
# by pytest (pytest/).
#
# The firmware is the same as app/: same sources (app/app.cmake), same Kconfig
# options (app/Kconfig), same configuration (app/prj.conf), same version
# (app/VERSION). Only test.conf of this directory is added on top, and native_sim.conf
# in simulation.

cmake_minimum_required(VERSION 3.28.0)

set(EF_APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../app)
# Same Kconfig options and configuration as app/, then test.conf on top.
set(KCONFIG_ROOT ${EF_APP_DIR}/Kconfig)
set(CONF_FILE ${EF_APP_DIR}/prj.conf)
list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/test.conf)
# Options of the simulation only (simulated time, console on stdin/stdout): on the board, time
# is real and the console is the UART of the debug probe (scripts/hw-test.sh).
if(BOARD MATCHES "^native_sim")
  list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_SOURCE_DIR}/native_sim.conf)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(integration_firmware)

include(${EF_APP_DIR}/app.cmake)

# Version of the application (zephyr/app_version.h): Zephyr generates it from the
# VERSION file of the application directory only, so it is generated here from app/VERSION,
# the same way.
set(EF_APP_VERSION_H ${ZEPHYR_BINARY_DIR}/include/generated/zephyr/app_version.h)
add_custom_command(
  OUTPUT ${EF_APP_VERSION_H}
  COMMAND ${CMAKE_COMMAND} -DZEPHYR_BASE=${ZEPHYR_BASE} -DOUT_FILE=${EF_APP_VERSION_H}
    -DVERSION_TYPE=APP -DVERSION_FILE=${EF_APP_DIR}/VERSION
    -P ${ZEPHYR_BASE}/cmake/gen_version_h.cmake
  DEPENDS ${EF_APP_DIR}/VERSION
)
add_custom_target(ef_app_version_h DEPENDS ${EF_APP_VERSION_H})
add_dependencies(app ef_app_version_h)

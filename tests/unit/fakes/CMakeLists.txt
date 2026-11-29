# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Unit tests of the fakes: they check that each fake behaves as promised, since
# every later test relies on them, and run the contract suites on the fakes.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_fakes)

target_sources(app PRIVATE
  src/test_fake_clock.cpp
  src/test_fake_sensor.cpp
  src/test_sensor_contract.cpp
  src/test_clock_contract.cpp
)

# Repository root, from tests/unit/fakes/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

# src/ first: it defines ef_ports and ef_core_build_rules(), used by tests/.
add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
add_subdirectory(${EF_REPO_DIR}/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
target_link_libraries(app PRIVATE ef_fakes ef_contract)

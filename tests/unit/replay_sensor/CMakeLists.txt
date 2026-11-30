# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Unit tests of the replay sensor adapter, paced by the fake clock: sensor
# contract suite, data rate, configuration check, end of dataset, faults.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_replay_sensor)

target_sources(app PRIVATE
  src/test_replay_contract.cpp
  src/test_replay_sensor.cpp
)

# Repository root, from tests/unit/replay_sensor/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

# src/ first: it defines ef_ports, ef_core_build_rules() and ef_add_recording().
add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
add_subdirectory(${EF_REPO_DIR}/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
target_link_libraries(app PRIVATE ef_adapters_replay ef_fakes ef_contract)

# Reference recordings of tests/data, built into the test application.
foreach(recording normal gap)
  ef_add_recording(app ${recording}
    ${EF_REPO_DIR}/tests/data/${recording}.csv
    ${EF_REPO_DIR}/tests/data/${recording}.json)
endforeach()

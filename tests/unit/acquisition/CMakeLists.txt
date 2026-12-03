# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Unit tests of the acquisition component of the core: module log, sample
# collector, windower and the acquisition facade, driven by the fakes.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_acquisition)

target_sources(app PRIVATE
  src/test_module_log.cpp
  src/test_sample_collector.cpp
  src/test_windower.cpp
  src/test_acquisition.cpp
)

# Repository root, from tests/unit/acquisition/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

# src/ first: it defines ef_ports, ef_core and ef_core_build_rules().
add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
add_subdirectory(${EF_REPO_DIR}/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
target_link_libraries(app PRIVATE ef_core ef_fakes)

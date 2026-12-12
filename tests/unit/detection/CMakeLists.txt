# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Unit tests of the features, the reference detector and the results of the core.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_detection)

target_sources(app PRIVATE
  src/test_features.cpp
  src/test_reference_detector.cpp
  src/test_results.cpp
)

# Repository root, from tests/unit/detection/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
add_subdirectory(${EF_REPO_DIR}/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
target_link_libraries(app PRIVATE ef_core ef_fakes)

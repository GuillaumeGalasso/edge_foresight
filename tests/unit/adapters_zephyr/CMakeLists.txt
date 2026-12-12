# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Tests of the Zephyr adapters, on the real RTOS services of native_sim: the
# clock contract suite on the clock adapter, and the log adapter output and
# drop counting, the drop-oldest queue, the console lines and the console
# transport.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_adapters_zephyr)

target_sources(app PRIVATE
  src/test_console_format.cpp
  src/test_console_transport.cpp
  src/test_drop_oldest_queue.cpp
  src/test_zephyr_clock.cpp
  src/test_zephyr_log.cpp
)

# Repository root, from tests/unit/adapters_zephyr/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

# src/ first: it defines ef_ports and ef_core_build_rules(), used by tests/.
add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
add_subdirectory(${EF_REPO_DIR}/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
target_link_libraries(app PRIVATE ef_adapters_zephyr ef_contract)

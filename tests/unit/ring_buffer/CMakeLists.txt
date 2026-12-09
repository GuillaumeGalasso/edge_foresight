# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Unit tests of the core ring buffer, alone: order, full, wrap-around,
# discard, high watermark.

cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(unit_ring_buffer)

target_sources(app PRIVATE
  src/test_ring_buffer.cpp
)

# Repository root, from tests/unit/ring_buffer/.
set(EF_REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)

# The ring buffer is a header-only template of the core: ef_core gives its
# include path, and through it the ports.
add_subdirectory(${EF_REPO_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/ef)
target_link_libraries(app PRIVATE ef_core)

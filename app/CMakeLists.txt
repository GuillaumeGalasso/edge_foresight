# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Device application: the composition root. It builds main.cpp, which creates
# the adapters and wires them into the core.

cmake_minimum_required(VERSION 3.28.0)

# Loads Zephyr and its build system; creates the "app" target that holds the
# application sources. The name of the target is always "app", whatever the
# project name.
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(app)

target_sources(app PRIVATE src/main.cpp)

# Portable core and ports. src/ is outside this directory, so its build
# directory is given explicitly.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_BINARY_DIR}/ef)

# Composition root: the core, the Zephyr adapters (clock, log, console transport)
# and the replay sensor adapter.
target_link_libraries(app PRIVATE ef_core ef_adapters_zephyr ef_adapters_replay)

# Recordings replayed by the simulation target: recordings/normal.hpp and
# recordings/anomaly.hpp (ef::recordings::kNormal, ef::recordings::kAnomaly).
set(EF_DATA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../tests/data)
foreach(recording normal anomaly)
  ef_add_recording(app ${recording}
    ${EF_DATA_DIR}/${recording}.csv ${EF_DATA_DIR}/${recording}.json)
endforeach()

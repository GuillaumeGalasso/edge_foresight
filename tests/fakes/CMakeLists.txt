# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Fakes of the ports, shared by the test applications.
#
# Fakes implement the port interfaces with a behaviour driven by the test.
# They are built with the core build rules (ports only, no RTOS headers, no
# CONFIG_* macros), which proves they are as portable as the core itself.

add_library(ef_fakes STATIC
  fake_clock.cpp
  fake_log.cpp
  fake_sensor.cpp
  fake_transport.cpp
)

# Ports and core build rules; also links ef_ports, so it is not repeated here.
ef_core_build_rules(ef_fakes)

# Expose tests/ so that fakes are included as "fakes/<name>.hpp",
# by the fakes themselves and by every test application that links them.
target_include_directories(ef_fakes PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Ports: header-only contracts between the core and the adapters.
# Standard library only, no RTOS dependency.

# INTERFACE library: nothing is compiled here, the headers are compiled by each
# target that includes them (ef_core, adapters, fakes, test applications).
add_library(ef_ports INTERFACE)

# Expose src/ so that ports are included as "ports/<name>.hpp". INTERFACE: given
# to every target that links ef_ports, directly or through ef_core / ef_fakes.
target_include_directories(ef_ports INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
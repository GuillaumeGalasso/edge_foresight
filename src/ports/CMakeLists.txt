# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Ports: header-only contracts between the core and the adapters.
# Standard library only, no RTOS dependency.

add_library(ef_ports INTERFACE)
target_include_directories(ef_ports INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
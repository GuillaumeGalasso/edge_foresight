# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Contract test suites of the ports (ADR-0008): written once against a port
# interface, run on every implementation of that port.
#
# Header-only: the suites use ztest, so they are compiled inside each test
# application, with the RTOS test framework available.

add_library(ef_contract INTERFACE)
target_link_libraries(ef_contract INTERFACE ef_ports)

# Expose tests/ so that suites are included as "contract/<port>/<name>.hpp".
target_include_directories(ef_contract INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)

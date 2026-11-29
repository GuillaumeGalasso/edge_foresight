# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Shared test support: libraries linked by the test applications.
#
# A test application adds this directory after src/, which defines ef_ports and
# ef_core_build_rules():
#
#   add_subdirectory(<repo>/src   ${CMAKE_CURRENT_BINARY_DIR}/ef)
#   add_subdirectory(<repo>/tests ${CMAKE_CURRENT_BINARY_DIR}/ef_tests)
#
# The test applications themselves (unit/, integration/, board/) are separate
# Zephyr projects, found and built one by one by Twister through their
# testcase.yaml. They are never added here.

# Fakes of the ports (ef_fakes)
add_subdirectory(fakes)

# Contract test suites of the ports (ef_contract)
add_subdirectory(contract)

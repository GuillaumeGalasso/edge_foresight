# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Portable core, built as a separate library that cannot see the RTOS.
#
# Isolation (SW-PORT-003):
#  - the library does not link zephyr_interface, so it gets no RTOS include
#    path: any #include <zephyr/...> fails to compile;
#  - it takes the RTOS compile options (CPU, ABI, C++ standard) so its objects
#    link with the firmware, except the -imacros of autoconf.h, so that no
#    CONFIG_* macro is visible in the core;
#  - scripts/check-core-isolation.sh proves it: it checks the includes of the
#    core against an approved list, and builds ef_core_isolation_probe, which
#    must fail.
#
# @relation(SW-PORT-003, scope=file)

# Applies the core build rules to a target.
function(ef_core_build_rules target)
  target_link_libraries(${target} PUBLIC ef_ports)
  target_compile_options(${target} PRIVATE
    "$<FILTER:$<TARGET_PROPERTY:zephyr_interface,INTERFACE_COMPILE_OPTIONS>,EXCLUDE,autoconf\\.h>"
  )
endfunction()

add_library(ef_core STATIC
  ports_check.cpp
)
ef_core_build_rules(ef_core)

# Negative test: same rules as the core, with a source that includes an RTOS
# header. Never built by default; scripts/check-core-isolation.sh expects it to fail.
add_library(ef_core_isolation_probe STATIC EXCLUDE_FROM_ALL
  ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/isolation/rtos_header_probe.cpp
)
ef_core_build_rules(ef_core_isolation_probe)
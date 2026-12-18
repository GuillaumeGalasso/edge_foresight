# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Adapters on the Zephyr API, shared by all boards: they implement the ports
# with the RTOS services.

add_library(ef_adapters_zephyr STATIC
  console_format.cpp
  console_transport.cpp
  zephyr_clock.cpp
  zephyr_log.cpp
)

# The ports, which the adapters implement. PUBLIC: the adapter headers expose
# the port classes to whoever uses them.
target_link_libraries(ef_adapters_zephyr PUBLIC ef_ports)

# The RTOS headers and compile options. PRIVATE: only the .cpp files include
# Zephyr; the adapter headers do not, so users get no RTOS dependency from them.
target_link_libraries(ef_adapters_zephyr PRIVATE zephyr_interface)

# The RTOS headers include files generated during the build (offsets, heap
# constants): build them before compiling the adapters.
add_dependencies(ef_adapters_zephyr zephyr_generated_headers)

# Expose src/ so that adapters are included as "adapters/zephyr/<name>.hpp".
target_include_directories(ef_adapters_zephyr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# Diagnostic commands of the shell: a driving adapter, which calls the core (status,
# recovery request). Development configuration only: built when the shell is
# (CONFIG_SHELL, cleared by prod.conf).
if(CONFIG_SHELL)
  add_library(ef_diag_shell STATIC diag_shell.cpp)
  target_link_libraries(ef_diag_shell PUBLIC ef_core ef_adapters_zephyr PRIVATE zephyr_interface)
  add_dependencies(ef_diag_shell zephyr_generated_headers)
endif()

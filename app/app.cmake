# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Sources and libraries of the device application, shared by the application
# itself (app/CMakeLists.txt) and by the integration tests, which build the same
# firmware with other options (tests/integration/firmware/).
#
# Needs: the Zephyr "app" target, and EF_APP_DIR set to the app/ directory.

target_sources(app PRIVATE ${EF_APP_DIR}/src/main.cpp)

# Portable core and ports. src/ is outside the application directory, so its
# build directory is given explicitly.
add_subdirectory(${EF_APP_DIR}/../src ${CMAKE_CURRENT_BINARY_DIR}/ef)

# Composition root: the core, the Zephyr adapters (clock, log, console transport)
# and the replay sensor adapter.
target_link_libraries(app PRIVATE ef_core ef_adapters_zephyr ef_adapters_replay)

# Diagnostic commands, with the shell only (development configuration).
if(CONFIG_SHELL)
  target_link_libraries(app PRIVATE ef_diag_shell)
endif()

# Recordings that the replay sensor can play, chosen by CONFIG_EF_REPLAY_RECORDING_*:
# recordings/<name>.hpp, ef::recordings::k<Name>.
set(EF_DATA_DIR ${EF_APP_DIR}/../tests/data)
foreach(recording normal anomaly gap)
  ef_add_recording(app ${recording}
    ${EF_DATA_DIR}/${recording}.csv ${EF_DATA_DIR}/${recording}.json)
endforeach()

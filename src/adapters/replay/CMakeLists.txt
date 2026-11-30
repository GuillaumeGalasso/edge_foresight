# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Replay sensor adapter: delivers a recorded dataset through the sensor port,
# paced by the clock port. It uses no RTOS service, so it is built with the
# core build rules, which proves it is as portable as the core.

add_library(ef_adapters_replay STATIC
  replay_sensor.cpp
)

# Ports and core build rules; also links ef_ports.
ef_core_build_rules(ef_adapters_replay)

# Expose src/ so that the adapter is included as "adapters/replay/<name>.hpp".
target_include_directories(ef_adapters_replay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# ef_add_recording(<target> <name> <csv> <json>)
#
# Converts a recording (CSV + JSON, dataset format of the ML pipeline note) into
# the header "recordings/<name>.hpp", regenerated when the recording or the
# converter changes, and makes it available to <target>. The header defines
# ef::recordings::k<Name>, a Recording for the replay sensor adapter.
function(ef_add_recording target name csv json)
  set(converter ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../../scripts/recording_to_cpp.py)
  set(include_root ${CMAKE_CURRENT_BINARY_DIR}/ef_recordings)
  set(output ${include_root}/recordings/${name}.hpp)

  add_custom_command(
    OUTPUT ${output}
    COMMAND ${PYTHON_EXECUTABLE} -I ${converter} ${name} ${csv} ${json} ${output}
    DEPENDS ${converter} ${csv} ${json}
    COMMENT "Converting recording ${name}"
    VERBATIM
  )
  target_sources(${target} PRIVATE ${output})
  target_include_directories(${target} PRIVATE ${include_root})
endfunction()

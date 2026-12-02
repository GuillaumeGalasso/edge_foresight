# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Adapters: implementations of the ports, grouped by technology.

# Adapters on the Zephyr API (ef_adapters_zephyr)
add_subdirectory(zephyr)

# Replay of recorded datasets (ef_adapters_replay, ef_add_recording())
add_subdirectory(replay)

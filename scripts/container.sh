#!/usr/bin/env bash

# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0

# Runs a command in the development container, with the whole west workspace
# mounted at /workdir. Without arguments, opens an interactive shell.
set -euo pipefail

usage() {
  cat <<'EOF'
Usage: scripts/container.sh [command...]

Runs any command in the development container, with the west workspace
mounted at /workdir. Without a command, opens an interactive shell.

Examples:
  scripts/container.sh                                  interactive shell
  scripts/container.sh west build -b native_sim/native/64 zephyr/samples/hello_world
  scripts/container.sh build/native_sim_native_64/zephyr/zephyr.exe
  scripts/container.sh west twister -p native_sim/native/64 -T edge_foresight/tests
  scripts/container.sh strictdoc export edge_foresight/docs/reqs

Related scripts:
  scripts/setup.sh      build the image and set up the workspace
  scripts/build.sh      build an application and print its SHA-256
  scripts/build-all.sh  build every board/configuration of the application
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  usage
  exit 0
fi

readonly IMAGE="edgeforesight-dev"
repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ws_dir="$(cd "${repo_dir}/.." && pwd)"
repo_name="$(basename "${repo_dir}")"

tty_args=()
if [[ -t 0 && -t 1 ]]; then
  tty_args=(-it)
fi

# Build timestamp fixed to the last commit, for reproducible binaries.
source_date_epoch="$(git -C "${repo_dir}" log -1 --format=%ct 2>/dev/null || echo 0)"

if [[ $# -eq 0 ]]; then
  set -- bash
fi

# No Docker Desktop hints after a failed command: some failures are expected (isolation probe).
DOCKER_CLI_HINTS=false docker run --rm ${tty_args[@]+"${tty_args[@]}"} \
  -v "${ws_dir}:/workdir" \
  -w "/workdir" \
  -e SOURCE_DATE_EPOCH="${source_date_epoch}" \
  -e EF_REPO="${repo_name}" \
  "${IMAGE}" "$@"
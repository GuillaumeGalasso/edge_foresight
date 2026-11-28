# shellcheck shell=bash
# shellcheck disable=SC2034  # variables are used by the scripts that source this file
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Shared definitions for the repository scripts. Sourced, never executed.
# Single place for: workspace paths, default application, configurations,
# build directory layout and output colours.

# Directories, resolved from this file's location.
EF_REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
EF_WS_DIR="$(cd "${EF_REPO_DIR}/.." && pwd)"
readonly EF_REPO_DIR EF_WS_DIR

# Default application, relative to the workspace.
readonly EF_DEFAULT_APP="edge_foresight/app"

# Colours only in a terminal, and never when NO_COLOR is set (https://no-color.org).
if [[ -t 1 && -z "${NO_COLOR:-}" ]]; then
  readonly EF_GREEN=$'\e[32m' EF_RED=$'\e[31m' EF_BOLD=$'\e[1m' EF_RESET=$'\e[0m'
else
  readonly EF_GREEN="" EF_RED="" EF_BOLD="" EF_RESET=""
fi

# ef_die <message>: print an error and exit.
ef_die() {
  echo "${EF_RED}error:${EF_RESET} $*" >&2
  exit 2
}

# ef_check_config <config>: fail unless the configuration is known.
ef_check_config() {
  case "$1" in
    dev | prod) ;;
    *) ef_die "unknown configuration '$1' (dev or prod)" ;;
  esac
}

# ef_build_dir <app_dir> <config> <board>: build directory, relative to the workspace.
ef_build_dir() {
  local app_name
  app_name="$(basename "$1")"
  echo "build/${app_name}/$2/${3//\//_}"
}
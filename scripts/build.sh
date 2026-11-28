#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Builds one application for one board and one configuration in the
# development container, then prints the SHA-256 of the produced binary.
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

usage() {
  cat <<'USAGE'
Usage: scripts/build.sh <board> [app_dir] [--config dev|prod] [-- <cmake args>...]
  board       e.g. native_sim/native/64 or frdm_mcxn947/mcxn947/cpu0
  app_dir     relative to the workspace, default edge_foresight/app
  --config    dev (default) or prod; prod adds <app_dir>/prod.conf on top of prj.conf
  cmake args  extra arguments passed to the build

Output: build/<app>/<config>/<board with / replaced by _>/

Examples:
  scripts/build.sh native_sim/native/64
  scripts/build.sh frdm_mcxn947/mcxn947/cpu0 --config prod
  scripts/build.sh native_sim/native/64 zephyr/samples/hello_world
USAGE
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  usage
  exit 0
fi
if [[ $# -lt 1 ]]; then
  usage >&2
  exit 2
fi

board="$1"
shift
app_dir="${EF_DEFAULT_APP}"
if [[ $# -gt 0 && "$1" != --* ]]; then
  app_dir="$1"
  shift
fi

config="dev"
if [[ "${1:-}" == "--config" ]]; then
  config="${2:-}"
  shift 2 || true
fi
ef_check_config "${config}"

cmake_args=()
if [[ "${config}" == "prod" ]]; then
  cmake_args=(-DEXTRA_CONF_FILE=prod.conf)
fi
if [[ "${1:-}" == "--" ]]; then
  shift
fi
cmake_args+=("$@")

build_dir="$(ef_build_dir "${app_dir}" "${config}" "${board}")"

echo "==> Building $(basename "${app_dir}") for ${board} (${config}) in ${build_dir}"
# ${arr[@]+"${arr[@]}"} keeps an empty array safe with `set -u` on bash 3.2 (macOS).
"${EF_REPO_DIR}/scripts/container.sh" \
  west build -p auto -b "${board}" -d "${build_dir}" "${app_dir}" \
  -- ${cmake_args[@]+"${cmake_args[@]}"}

out="${EF_WS_DIR}/${build_dir}/zephyr"
for f in zephyr.bin zephyr.exe; do
  if [[ -f "${out}/${f}" ]]; then
    echo "==> SHA-256 of ${build_dir}/zephyr/${f}"
    shasum -a 256 "${out}/${f}"
  fi
done
#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Flashes a built application on the board, from the host (not the container).
# Prints the SHA-256 of the flashed binary, to know exactly what runs.
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

usage() {
  cat <<'USAGE'
Usage: scripts/flash.sh <board> [app_dir] [--config dev|prod]
  board       e.g. frdm_mcxn947/mcxn947/cpu0
  app_dir     relative to the workspace, default edge_foresight/app
  --config    dev (default) or prod

Flashes the binary already built by scripts/build.sh (it builds nothing): build first.
Requires NXP LinkServer on the host. LinkServer leaves the processor halted: open the
console, then press RESET.

Examples:
  scripts/flash.sh frdm_mcxn947/mcxn947/cpu0
  scripts/flash.sh frdm_mcxn947/mcxn947/cpu0 --config prod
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
fi
ef_check_config "${config}"

# LinkServer device name for each supported board.
case "${board}" in
  frdm_mcxn947/mcxn947/cpu0) device="MCXN947:FRDM-MCXN947" ;;
  native_sim/*) ef_die "${board} is a simulation target: run it with scripts/container.sh" ;;
  *) ef_die "no flashing support for board '${board}'" ;;
esac

command -v LinkServer >/dev/null || ef_die "LinkServer not found in PATH (see docs/getting-started.md)"

build_dir="$(ef_build_dir "${app_dir}" "${config}" "${board}")"
out="${EF_WS_DIR}/${build_dir}/zephyr"
[[ -f "${out}/zephyr.elf" ]] || ef_die "${build_dir}/zephyr/zephyr.elf not found: build it first with scripts/build.sh"

echo "==> Flashing ${build_dir} on ${board}"
echo "==> SHA-256 of zephyr.bin: $(shasum -a 256 "${out}/zephyr.bin" | cut -d' ' -f1)"
LinkServer flash "${device}" load "${out}/zephyr.elf"
echo "${EF_GREEN}==> Flashed.${EF_RESET} Open the console and press RESET to see the boot banner."
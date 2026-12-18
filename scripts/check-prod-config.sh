#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Proves that the production build has no diagnostic interface (SW-DIAG-004, SYS-SEC-014):
#  1. its configuration does not enable the shell;
#  2. its link map holds no object of the diagnostic commands.
# Reads the build made by scripts/build-all.sh; builds nothing.
# Usage: scripts/check-prod-config.sh
# @relation(SW-DIAG-004, scope=file)
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

# The delivered binary: same board as in build-all.sh.
readonly BOARD="frdm_mcxn947/mcxn947/cpu0"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '4,9s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
  exit 0
fi

build_dir="${EF_WS_DIR}/$(ef_build_dir "${EF_DEFAULT_APP}" prod "${BOARD}")/zephyr"
config="${build_dir}/.config"
map="${build_dir}/zephyr.map"
for f in "${config}" "${map}"; do
  [[ -f "${f}" ]] || ef_die "${f} is missing: run scripts/build-all.sh first"
done

echo "==> Configuration of the production build"
if grep -q "^CONFIG_SHELL=y" "${config}"; then
  ef_die "the shell is enabled in the production build (${config})"
fi

echo "==> Link map of the production build"
if grep -q "diag_shell" "${map}"; then
  ef_die "the diagnostic commands are linked in the production build (${map})"
fi

echo "${EF_GREEN}==> No diagnostic interface in the production build${EF_RESET}"

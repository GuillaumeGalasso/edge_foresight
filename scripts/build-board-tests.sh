#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Builds the firmware of each integration scenario for the board (tests/integration/firmware,
# testcase.yaml), in the development container, for the tests on the board (scripts/hw-test.sh).
# Output (relative to the workspace): build/board-tests/<scenario>/zephyr.elf
# Usage: scripts/build-board-tests.sh
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

# Board of the tests on hardware; same as in package-board.sh.
readonly BOARD="frdm_mcxn947/mcxn947/cpu0"
readonly TWISTER_DIR="build/twister-board"
readonly OUT_DIR="build/board-tests"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '4,8s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
  exit 0
fi

repo="$(basename "${EF_REPO_DIR}")"
echo "==> Building the integration scenarios for ${BOARD}"
# The container builds and copies: on the CI, the runner user may not write in its folders.
# shellcheck disable=SC2016  # expanded inside the container, not here
"${EF_REPO_DIR}/scripts/container.sh" bash -c '
  set -euo pipefail
  repo="$1" board="$2" twister_dir="$3" out_dir="$4"
  west twister -T "${repo}/tests/integration" -p "${board}" --build-only \
    --outdir "${twister_dir}" --clobber-output --inline-logs
  rm -rf "${out_dir}"
  for elf in $(find "${twister_dir}" -path "*/zephyr/zephyr.elf" | LC_ALL=C sort); do
    scenario="$(basename "$(dirname "$(dirname "${elf}")")")"
    mkdir -p "${out_dir}/${scenario}"
    cp "${elf}" "${out_dir}/${scenario}/"
  done
' _ "${repo}" "${BOARD}" "${TWISTER_DIR}" "${OUT_DIR}"

count="$(find "${EF_WS_DIR}/${OUT_DIR}" -name zephyr.elf | wc -l | tr -d ' ')"
[[ "${count}" -gt 0 ]] || ef_die "no scenario built in ${OUT_DIR}"
echo "${EF_GREEN}==> ${count} scenarios built in ${OUT_DIR}${EF_RESET}"

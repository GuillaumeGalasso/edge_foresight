#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Gathers what the hardware tests use, after scripts/build-all.sh and
# scripts/build-board-tests.sh: the board binaries of each configuration, the firmware of each
# integration scenario and the test scripts, with a SHA-256 manifest. The CI attests this directory
# (ADR-0003); the maintainer verifies it before flashing.
#
# Output (relative to the workspace): build/dist/
#   <board>-<config>/zephyr.elf, zephyr.bin   (the board's flash tools take either)
#   scenarios/<scenario>/zephyr.elf           (firmware of each integration scenario)
#   tests.tar.gz      the test scripts, reproducible (fixed order, owner and date): the
#                     integration tests and the host scripts of scripts/hw-test.sh
#   SHA256SUMS        one line per file, sha256sum format
# Usage: scripts/package-board.sh
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

# Board configurations delivered for the hardware tests; same names as in build-all.sh.
readonly BOARD="frdm_mcxn947/mcxn947/cpu0"
readonly CONFIGS=(dev prod)
readonly DIST_DIR="${EF_WS_DIR}/build/dist"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '4,16s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
  exit 0
fi

# GNU tar (macOS has BSD tar): run in the toolchain container, unless already in it or in a
# Linux shell with GNU tar and sha256sum (EF_NO_CONTAINER=1).
if [[ ! -f /.dockerenv && -z "${EF_NO_CONTAINER:-}" ]]; then
  exec "${EF_REPO_DIR}/scripts/container.sh" \
    bash "$(basename "${EF_REPO_DIR}")/scripts/package-board.sh" "$@"
fi

rm -rf "${DIST_DIR}"
mkdir -p "${DIST_DIR}"

for config in "${CONFIGS[@]}"; do
  build_dir="${EF_WS_DIR}/$(ef_build_dir "${EF_DEFAULT_APP}" "${config}" "${BOARD}")/zephyr"
  out_dir="${DIST_DIR}/${BOARD//\//_}-${config}"
  mkdir -p "${out_dir}"
  for f in zephyr.elf zephyr.bin; do
    [[ -f "${build_dir}/${f}" ]] || ef_die "${build_dir}/${f} is missing: run scripts/build-all.sh first"
    cp "${build_dir}/${f}" "${out_dir}/"
  done
done

scenarios_dir="${EF_WS_DIR}/build/board-tests"
[[ -d "${scenarios_dir}" ]] || ef_die "${scenarios_dir} is missing: run scripts/build-board-tests.sh first"
mkdir -p "${DIST_DIR}/scenarios"
cp -R "${scenarios_dir}/." "${DIST_DIR}/scenarios/"

# Test scripts: same bytes for the same commit (order, owner, modes, date and gzip header fixed).
source_date_epoch="$(git -C "${EF_REPO_DIR}" log -1 --format=%ct)"
tar --sort=name --mtime="@${source_date_epoch}" --owner=0 --group=0 --numeric-owner \
  --mode=u+rwX,go+rX,go-w \
  --exclude=__pycache__ -C "${EF_REPO_DIR}" -cf - tests/integration \
  scripts/board_bridge.py scripts/hw_report.py |
  gzip -n >"${DIST_DIR}/tests.tar.gz"

(cd "${DIST_DIR}" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | LC_ALL=C sort |
  xargs sha256sum >SHA256SUMS)

echo "${EF_GREEN}==> Board artifacts in build/dist${EF_RESET}"
cat "${DIST_DIR}/SHA256SUMS"

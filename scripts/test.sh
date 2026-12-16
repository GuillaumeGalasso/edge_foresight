#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Runs all simulation tests with Twister, in the toolchain container, on
# native_sim, with AddressSanitizer and UndefinedBehaviorSanitizer.
# JUnit report: build/twister/twister_report.xml (relative to the workspace).
#
# Usage: scripts/test.sh [--tag <tag>]... [--no-sanitizers] [-- <twister arguments>]
#   --tag <tag>       run only the test applications with this tag (unit, integration)
#   --no-sanitizers   build without the sanitizers, to compare or to go faster
#   -- <arguments>    passed to Twister as they are, for example: -- -s <test id>
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

readonly BOARD="native_sim/native/64"
readonly OUT_DIR="build/twister"

usage() {
  sed -n '9,13s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
}

tags=()
sanitizers=(--enable-asan --enable-ubsan)
extra=()
while [[ $# -gt 0 ]]; do
  case "$1" in
    --tag)
      [[ $# -ge 2 ]] || ef_die "--tag needs a value"
      tags+=(--tag "$2")
      shift 2
      ;;
    --no-sanitizers)
      sanitizers=()
      shift
      ;;
    --)
      shift
      extra=("$@")
      break
      ;;
    -h | --help)
      usage
      exit 0
      ;;
    *)
      usage >&2
      ef_die "unknown argument '$1'"
      ;;
  esac
done

echo "${EF_BOLD}==> Simulation tests on ${BOARD}${EF_RESET}"
"${EF_REPO_DIR}/scripts/container.sh" \
  west twister \
  -T edge_foresight/tests \
  -p "${BOARD}" \
  --outdir "${OUT_DIR}" \
  --clobber-output \
  --inline-logs \
  ${sanitizers[@]+"${sanitizers[@]}"} \
  ${tags[@]+"${tags[@]}"} \
  ${extra[@]+"${extra[@]}"}

# Twister passes a test whose markers it lost (START, PASS) and only warns about it: such a
# test may have failed unseen, so the run fails.
if grep -qE "without START detected|force status" "${EF_WS_DIR}/${OUT_DIR}/twister.log"; then
  ef_die "Twister lost the markers of a test and guessed its status (see ${OUT_DIR}/twister.log)"
fi

echo "${EF_GREEN}==> All simulation tests passed${EF_RESET} (report: ${OUT_DIR}/twister_report.xml)"

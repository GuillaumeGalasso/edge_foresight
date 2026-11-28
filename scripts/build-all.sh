#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Builds the application for every board/configuration pair.
# The single place where the build matrix is defined; used by the CI and locally.
# Usage: scripts/build-all.sh
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

# One line per build: "<board> <config>".
# Production is built for the board only: it is the delivered binary.
readonly MATRIX=(
  "native_sim/native/64 dev"
  "frdm_mcxn947/mcxn947/cpu0 dev"
  "frdm_mcxn947/mcxn947/cpu0 prod"
)
readonly RULE="------------------------------------------------------------"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  echo "Usage: scripts/build-all.sh   (builds ${EF_DEFAULT_APP} for ${#MATRIX[@]} board/configuration pairs)"
  exit 0
fi

results=()
total=${#MATRIX[@]}
index=0

for entry in "${MATRIX[@]}"; do
  read -r board config <<<"${entry}"
  index=$((index + 1))
  echo
  echo "${EF_BOLD}${RULE}${EF_RESET}"
  echo "${EF_BOLD}[${index}/${total}] ${board} (${config})${EF_RESET}"
  echo "${EF_BOLD}${RULE}${EF_RESET}"

  start=${SECONDS}
  if ! "${EF_REPO_DIR}/scripts/build.sh" "${board}" "${EF_DEFAULT_APP}" --config "${config}"; then
    echo
    echo "${EF_RED}${EF_BOLD}FAILED${EF_RESET} ${board} (${config})" >&2
    exit 1
  fi
  results+=("${EF_GREEN}PASS${EF_RESET}  ${board} (${config})  $((SECONDS - start)) s")
done

echo
echo "${EF_BOLD}${RULE}${EF_RESET}"
printf '%s\n' "${results[@]}"
echo "${EF_GREEN}${EF_BOLD}All ${total} builds passed${EF_RESET}"
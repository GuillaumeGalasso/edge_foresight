#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Proves the isolation of the portable core (SW-PORT-003):
#  1. every include of src/core is a port header, a core header or an approved
#     standard header;
#  2. a source compiled with the core build rules cannot include an RTOS header:
#     the probe target ef_core_isolation_probe must fail to build.
# Usage: scripts/check-core-isolation.sh
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

readonly BOARD="native_sim/native/64"
readonly BUILD_DIR="build/isolation"
readonly LOG_FILE="${EF_WS_DIR}/${BUILD_DIR}/probe.log"

echo "==> Checking the includes of the core"
"${EF_REPO_DIR}/scripts/container.sh" \
  python3 -I edge_foresight/scripts/check_core_includes.py edge_foresight

echo "==> Building the isolation probe (expected to fail)"
mkdir -p "$(dirname "${LOG_FILE}")"
if "${EF_REPO_DIR}/scripts/container.sh" \
  west build -p auto -b "${BOARD}" -d "${BUILD_DIR}" "${EF_DEFAULT_APP}" \
  -t ef_core_isolation_probe >"${LOG_FILE}" 2>&1; then
  ef_die "the isolation probe compiled: the core can see RTOS headers (see ${LOG_FILE})"
fi
if ! grep -q "zephyr/kernel.h: No such file" "${LOG_FILE}"; then
  ef_die "the isolation probe failed for another reason (see ${LOG_FILE})"
fi

echo "${EF_GREEN}==> Core isolation verified${EF_RESET}"
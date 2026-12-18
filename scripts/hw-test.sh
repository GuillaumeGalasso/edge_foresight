#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Tests on the board: the integration tests of tests/integration/firmware, the same pytest
# functions as on native_sim, run on the FRDM-MCXN947 (ADR-0003, docs/design/notes/ci.md).
# For each scenario: flash its firmware, then each test resets the board and reads its console
# through scripts/board_bridge.py; pytest runs in the development container. Then the stack
# peaks are checked against a limit and the console against cut lines (scripts/hw_report.py).
# By default the firmware and the test scripts come from the CI: the board artifacts of the
# last successful run on main, checked against their manifest and their attestation.
# Runs on the host (macOS, Docker Desktop), with LinkServer; started by the maintainer only.
#
# Usage: scripts/hw-test.sh [options]
#   --run <id>         CI run of main to take the artifacts from (default: the last success)
#   --local            the local builds instead (scripts/build-board-tests.sh) and this checkout
#   --no-build         with --local: the scenarios already built, to iterate on the tests
#   --slow             the slow scenarios too (endurance: ten minutes)
#   --scenario <name>  this scenario only (repeatable), e.g. edgeforesight.integration.normal
#   --port <device>    serial port of the board (default: the only /dev/cu.usbmodem*)
#   --stack-limit <%>  highest stack peak allowed, in % of the size (default 75)
#
# Output (relative to the workspace): build/hw/results/ (summary.md, console.log, one folder
# per scenario: console of each test, JUnit report, stack peaks).
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

# LinkServer name of the board of scripts/build-board-tests.sh (frdm_mcxn947/mcxn947/cpu0).
readonly DEVICE="MCXN947:FRDM-MCXN947"
readonly HW_DIR="build/hw"
readonly RESULTS_DIR="${HW_DIR}/results"
readonly REPO_SLUG="GuillaumeGalasso/edge_foresight"
# The first window ends at 1.024 s after the start of the acquisition; on the board the
# acquisition starts a little after the boot, so the times of the records are later by this
# much at most (pytest/test_firmware.py, EF_START_OFFSET_MAX_US).
readonly START_OFFSET_MAX_US=20000

usage() { sed -n '14,24s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"; }

run_id="" local_mode=0 build=1 slow=0 port="" stack_limit=75
scenarios=()
while [[ $# -gt 0 ]]; do
  case "$1" in
    --run) run_id="${2:?--run needs an id}"; shift 2 ;;
    --local) local_mode=1; shift ;;
    --no-build) build=0; shift ;;
    --slow) slow=1; shift ;;
    --scenario) scenarios+=("${2:?--scenario needs a name}"); shift 2 ;;
    --port) port="${2:?--port needs a device}"; shift 2 ;;
    --stack-limit) stack_limit="${2:?--stack-limit needs a value}"; shift 2 ;;
    -h | --help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
  esac
done

command -v LinkServer >/dev/null || ef_die "LinkServer not found in PATH (see docs/getting-started.md)"
if [[ -z "${port}" ]]; then
  ports=(/dev/cu.usbmodem*)
  [[ -e "${ports[0]}" ]] || ef_die "no /dev/cu.usbmodem* port: is the board connected on its MCU-Link port?"
  [[ ${#ports[@]} -eq 1 ]] || ef_die "several serial ports (${ports[*]}): choose one with --port"
  port="${ports[0]}"
fi

rm -rf "${EF_WS_DIR:?}/${HW_DIR}/results"
mkdir -p "${EF_WS_DIR}/${RESULTS_DIR}"

# ---- Firmware and test scripts --------------------------------------------------------
if [[ ${local_mode} -eq 1 ]]; then
  [[ -n "${run_id}" ]] && ef_die "--local and --run exclude each other"
  if [[ ${build} -eq 1 ]]; then
    "${EF_REPO_DIR}/scripts/build-board-tests.sh"
  fi
  tests_root="$(basename "${EF_REPO_DIR}")"
  firmware_dir="build/board-tests"
  echo "==> Local builds and test scripts of this checkout (not attested)"
else
  command -v gh >/dev/null || ef_die "GitHub CLI (gh) not found"
  if [[ -z "${run_id}" ]]; then
    run_id="$(gh run list -R "${REPO_SLUG}" --workflow ci.yml --branch main --event push \
      --status success --limit 1 --json databaseId -q ".[0].databaseId")"
    [[ -n "${run_id}" ]] || ef_die "no successful CI run on main"
  fi
  dist="${EF_WS_DIR}/${HW_DIR}/dist"
  rm -rf "${dist}" "${EF_WS_DIR:?}/${HW_DIR}/tests"
  echo "==> Board artifacts of CI run ${run_id}"
  gh run download "${run_id}" -R "${REPO_SLUG}" -n board-artifacts -D "${dist}"
  (cd "${dist}" && shasum -a 256 --check --strict --quiet SHA256SUMS) ||
    ef_die "the artifacts do not match their manifest"
  echo "==> Attestations: built by ci.yml from main"
  while read -r _ file; do
    gh attestation verify "${dist}/${file}" -R "${REPO_SLUG}" \
      --signer-workflow "${REPO_SLUG}/.github/workflows/ci.yml" \
      --source-ref refs/heads/main >/dev/null ||
      ef_die "${file}: attestation not verified"
  done <"${dist}/SHA256SUMS"
  mkdir -p "${EF_WS_DIR}/${HW_DIR}/tests"
  tar -xzf "${dist}/tests.tar.gz" -C "${EF_WS_DIR}/${HW_DIR}/tests"
  tests_root="${HW_DIR}/tests"
  firmware_dir="${HW_DIR}/dist/scenarios"
fi

# ---- Scenarios ------------------------------------------------------------------------
# One line per scenario of testcase.yaml: name, slow (0 or 1), pytest functions.
# shellcheck disable=SC2016  # expanded inside the container, not here
plan="$("${EF_REPO_DIR}/scripts/container.sh" python3 -I -c '
import sys, yaml
tests = yaml.safe_load(open(sys.argv[1]))["tests"]
for name, spec in tests.items():
    tags = spec.get("tags", [])
    tags = tags.split() if isinstance(tags, str) else tags
    print(name, int("slow" in tags), " ".join(spec["harness_config"]["pytest_root"]))
' "${tests_root}/tests/integration/firmware/testcase.yaml" </dev/null)"

# ---- Bridge to the console of the board -----------------------------------------------
port_file="${EF_WS_DIR}/${HW_DIR}/bridge.port"
rm -f "${port_file}"
python3 -I "${EF_WS_DIR}/${tests_root}/scripts/board_bridge.py" "${port}" "${port_file}" \
  "${EF_WS_DIR}/${RESULTS_DIR}/console.log" LinkServer reset "${DEVICE}" &
bridge_pid=$!
trap 'kill "${bridge_pid}" 2>/dev/null || true' EXIT
for _ in $(seq 50); do
  [[ -s "${port_file}" ]] && break
  sleep 0.1
done
[[ -s "${port_file}" ]] || ef_die "the bridge did not start (serial port ${port})"
bridge_port="$(cat "${port_file}")"

# ---- Run ------------------------------------------------------------------------------
ran=0
while read -r name is_slow functions; do
  if [[ ${#scenarios[@]} -gt 0 && ! " ${scenarios[*]} " == *" ${name} "* ]]; then
    continue
  fi
  if [[ ${is_slow} -eq 1 && ${slow} -eq 0 && ${#scenarios[@]} -eq 0 ]]; then
    echo "==> ${name}: slow, skipped (--slow)"
    continue
  fi
  elf="${EF_WS_DIR}/${firmware_dir}/${name}/zephyr.elf"
  [[ -f "${elf}" ]] || ef_die "no firmware for ${name} (${elf})"
  ran=$((ran + 1))
  echo
  echo "${EF_BOLD}==> ${name}${EF_RESET}"
  mkdir -p "${EF_WS_DIR}/${RESULTS_DIR}/${name}"
  LinkServer flash "${DEVICE}" load "${elf}" >"${EF_WS_DIR}/${RESULTS_DIR}/${name}/flash.log" 2>&1 ||
    ef_die "flashing ${name} failed (${RESULTS_DIR}/${name}/flash.log)"
  # Test failures are reported by hw_report.py, after every scenario.
  # shellcheck disable=SC2016,SC2086  # expanded inside the container; functions split on purpose
  "${EF_REPO_DIR}/scripts/container.sh" env \
    ZEPHYR_BASE=/workdir/zephyr \
    EF_DUT_ADDRESS="host.docker.internal:${bridge_port}" \
    EF_HW_OUT="/workdir/${RESULTS_DIR}/${name}" \
    EF_START_OFFSET_MAX_US="${START_OFFSET_MAX_US}" \
    PYTHONPATH="/workdir/zephyr/scripts/pylib/pytest-twister-harness/src:/workdir/${tests_root}/tests/integration/firmware/pytest" \
    bash -c 'cd "$1" && shift && python3 -m pytest -p no:twister_harness -p board_dut -q \
      -o cache_dir=/tmp/pytest-cache --junitxml="$1" "${@:2}"' \
    _ "${tests_root}/tests/integration/firmware" "/workdir/${RESULTS_DIR}/${name}/junit.xml" \
    ${functions} </dev/null || true
done <<<"${plan}"
[[ ${ran} -gt 0 ]] || ef_die "no scenario ran"

# ---- Result ---------------------------------------------------------------------------
echo
report() {
  "${EF_REPO_DIR}/scripts/container.sh" python3 -I "${tests_root}/scripts/hw_report.py" "$@" \
    "${RESULTS_DIR}" "${stack_limit}" </dev/null
}
report --markdown >"${EF_WS_DIR}/${RESULTS_DIR}/summary.md" || true
status=0
report || status=$?
if [[ ${status} -eq 0 ]]; then
  echo "${EF_GREEN}==> Board tests passed${EF_RESET} (${RESULTS_DIR})"
else
  echo "${EF_RED}==> Board tests failed${EF_RESET} (${RESULTS_DIR})" >&2
fi
exit "${status}"

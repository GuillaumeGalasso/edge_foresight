#!/usr/bin/env bash
# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Traceability report: the requirements of docs/reqs/, linked to the code and the tests that
# carry their @relation markers (StrictDoc, strictdoc_config.py), with the requirement coverage
# and the test results as badge files. The CI publishes it on GitHub Pages (docs/design/notes/ci.md).
# Fails when StrictDoc skips a marker: a requirement would silently lose its link.
# Usage: scripts/trace.sh [twister.json, relative to the workspace]
set -euo pipefail
# shellcheck source=lib/common.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/common.sh"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '4,9s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
  exit 0
fi
twister_json="${1:-}"
if [[ -n "${twister_json}" && ! -f "${EF_WS_DIR}/${twister_json}" ]]; then
  ef_die "${twister_json} is missing: run scripts/test.sh first"
fi

readonly OUT_DIR="build/trace"
repo="$(basename "${EF_REPO_DIR}")"

echo "==> Traceability report in ${OUT_DIR}/site"
# The container writes the report: on the CI, the runner user may not write in a folder
# created by the image user.
# shellcheck disable=SC2016  # expanded inside the container, not here
"${EF_REPO_DIR}/scripts/container.sh" bash -c '
  set -euo pipefail
  repo="$1" out="$2" twister="$3"
  rm -rf "${out}"
  mkdir -p "${out}"
  strictdoc export "${repo}" --output-dir "${out}" 2>&1 | tee "${out}/strictdoc.log"
  if grep -q "skipping a scope" "${out}/strictdoc.log"; then
    grep "skipping a scope" "${out}/strictdoc.log" >&2
    echo "error: StrictDoc skipped @relation markers (CLAUDE.md, requirements rules)" >&2
    exit 1
  fi
  # Site published on GitHub Pages: the report under requirements/, the badges, and a root
  # page that leads to the report.
  mkdir -p "${out}/site"
  cp -R "${out}/html" "${out}/site/requirements"
  printf "%s\n" "<!DOCTYPE html>" \
    "<meta http-equiv=\"refresh\" content=\"0; url=requirements/\">" \
    "<title>EdgeForesight</title><a href=\"requirements/\">Requirements and traceability</a>" \
    > "${out}/site/index.html"
  python3 -I "${repo}/scripts/trace_report.py" "${repo}" "${out}/site/badges" ${twister:+"${twister}"} \
    > "${out}/summary.md"
' _ "${repo}" "${OUT_DIR}" "${twister_json}"

cat "${EF_WS_DIR}/${OUT_DIR}/summary.md"
echo "${EF_GREEN}==> Report: ${OUT_DIR}/site/requirements/index.html${EF_RESET}"

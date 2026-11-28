#!/usr/bin/env bash
# Builds an application in the development container and prints the SHA-256
# of the produced binary.
set -euo pipefail

usage() {
  cat <<'EOF'
Usage: scripts/build.sh <board> <app_dir> [build_dir]
  board     e.g. native_sim/native/64 or frdm_mcxn947/mcxn947/cpu0
  app_dir   relative to the workspace, e.g. zephyr/samples/hello_world
  build_dir relative to the workspace, default build/<board with / replaced by _>
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  usage
  exit 0
fi

if [[ $# -lt 2 ]]; then
  usage >&2
  exit 2
fi

board="$1"
app_dir="$2"
build_dir="${3:-build/${board//\//_}}"
repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

"${repo_dir}/scripts/container.sh" \
  west build -p auto -b "${board}" -d "${build_dir}" "${app_dir}"

out="${repo_dir}/../${build_dir}/zephyr"
for f in zephyr.bin zephyr.exe; do
  if [[ -f "${out}/${f}" ]]; then
    echo "==> SHA-256 of ${build_dir}/zephyr/${f}"
    shasum -a 256 "${out}/${f}"
  fi
done
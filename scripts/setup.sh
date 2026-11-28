#!/usr/bin/env bash

# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0

# Builds the development image and initialises or updates the west workspace.
# Fails if the SDK in the image does not match the SDK expected by the pinned Zephyr.
# Run from anywhere; safe to run again.
# Usage: scripts/setup.sh
set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

echo "==> Building the development image"
docker build -t edgeforesight-dev -f "${repo_dir}/.devcontainer/Dockerfile" "${repo_dir}/.devcontainer"

echo "==> Initialising and updating the west workspace"
# shellcheck disable=SC2016  # expanded inside the container, not here
"${repo_dir}/scripts/container.sh" bash -c '
  set -euo pipefail
  if [[ ! -d .west ]]; then
    west init -l "${EF_REPO}"
  fi
  west update --narrow --fetch-opt=--depth=1

  # The SDK in the image must match the SDK expected by the pinned Zephyr.
  expected_sdk="$(cat zephyr/SDK_VERSION)"
  if [[ "${expected_sdk}" != "${ZSDK_VERSION}" ]]; then
    echo "error: Zephyr expects SDK ${expected_sdk}, image provides ${ZSDK_VERSION}." >&2
    echo "Update ZEPHYR_BUILD_VERSION in .devcontainer/Dockerfile." >&2
    exit 1
  fi
  echo "SDK ${ZSDK_VERSION} matches Zephyr"
'

echo "==> Workspace ready"
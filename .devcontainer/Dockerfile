# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0

# Development and CI image.

# Zephyr v4.5.0 expects Zephyr SDK 1.0.1 (zephyr-build v0.30.0).
ARG ZEPHYR_BUILD_VERSION=v0.30.0
ARG STRICTDOC_VERSION=0.32.2

FROM ghcr.io/zephyrproject-rtos/zephyr-build:${ZEPHYR_BUILD_VERSION}

# Bring the version declared above into scope after FROM.
ARG STRICTDOC_VERSION

USER root
RUN pip install --no-cache-dir strictdoc==${STRICTDOC_VERSION}

# The workspace is mounted from the host and owned by the host user:
# let Git work in it from the container user.
RUN git config --system --add safe.directory '*'
USER user

# The upstream entrypoint starts a VNC desktop; not needed here.
ENTRYPOINT []
CMD ["bash"]
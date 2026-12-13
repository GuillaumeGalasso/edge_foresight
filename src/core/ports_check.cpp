/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ports_check.cpp
 * @brief Compiles every port header under the core build rules.
 *
 * The ports are header-only: a header that no source file includes is never
 * compiled, so its errors and layout assertions would stay hidden. This file
 * includes each port header once, with the core build rules (no RTOS headers,
 * no CONFIG_* macros). A green build therefore proves that every port header
 * compiles on its own, that its static_assert checks hold on each target, and
 * that it needs no RTOS header.
 *
 * It also gives the ef_core static library a source file until real core
 * sources exist. Keep it afterwards: it still covers port headers that no
 * core module includes yet.
 */

// @relation(SW-PORT-003, scope=file)

#include "ports/clock.hpp"
#include "ports/detection.hpp"
#include "ports/health.hpp"
#include "ports/log.hpp"
#include "ports/model_version.hpp"
#include "ports/operating_state.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"
#include "ports/transport.hpp"

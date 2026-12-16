/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_format.hpp
 * @brief Text lines of the console transport: one record per line, fields as
 * key=value, easy to parse by a script.
 *
 * @relation(SW-TCON-001, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_CONSOLE_FORMAT_HPP
#define ADAPTERS_ZEPHYR_CONSOLE_FORMAT_HPP

#include <cstddef>
#include <span>

#include "ports/detection.hpp"
#include "ports/health.hpp"
#include "ports/operating_state.hpp"

namespace ef::adapter::zephyr
{

/// Smallest line buffer that holds any record: the longest line, terminating '\0' included.
inline constexpr std::size_t kLineBufferSize = 400;

/**
 * @brief Writes a detection record as one line, without line feed:
 *
 *     detection end_us=1024000 decision=anomaly score_milli=2500 detector=reference model=0.0.0
 *
 * decision: normal, anomaly. detector: ml, baseline, reference. score_milli:
 * score × 1000, rounded to the nearest, saturating at 4294967295.
 *
 * @param record Record to write.
 * @param line Buffer of the caller; '\0'-terminated on return when not empty.
 * @return Characters written, '\0' excluded; 0 when the line does not fit (empty string).
 */
std::size_t format_detection(const Detection& record, std::span<char> line);

/**
 * @brief Writes a health record as one line, without line feed:
 *
 *     health uptime_us=5000000 state=running samples_acquired=5000 samples_lost=0
 *     windows_processed=9 detections_published=9 log_messages_dropped=0
 *     publications_dropped=0 errors_sensor=0 errors_acquisition=0 errors_detector=0
 *     errors_transport=0 errors_log=0 model=1.2.3
 *
 * (one line; wrapped here). state: initializing, running, degraded, fault.
 *
 * @param record Record to write.
 * @param line Buffer of the caller; '\0'-terminated on return when not empty.
 * @return Characters written, '\0' excluded; 0 when the line does not fit (empty string).
 */
std::size_t format_health(const Health& record, std::span<char> line);

/**
 * @brief Name of an operating state in the console lines: health records and
 * diagnostic commands.
 * @param state Operating state.
 * @return "initializing", "running", "degraded" or "fault"; "unknown" otherwise.
 */
[[nodiscard]] const char* state_name(OperatingState state);

} // namespace ef::adapter::zephyr

#endif // ADAPTERS_ZEPHYR_CONSOLE_FORMAT_HPP

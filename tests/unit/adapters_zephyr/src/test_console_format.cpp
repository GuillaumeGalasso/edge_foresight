/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_console_format.cpp
 * @brief Unit tests of the console lines: exact text, names of the values,
 *        score rounding, longest line, buffer too small.
 */

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include <zephyr/ztest.h>

#include "adapters/zephyr/console_format.hpp"
#include "ports/detection.hpp"
#include "ports/health.hpp"

using ef::Decision;
using ef::Detection;
using ef::DetectorType;
using ef::Health;
using ef::OperatingState;
using ef::adapter::zephyr::format_detection;
using ef::adapter::zephyr::format_health;
using ef::adapter::zephyr::kLineBufferSize;

namespace
{

std::array<char, kLineBufferSize> line;

/// Detection record of the examples of the header.
Detection detection(Decision decision, float score, DetectorType detector)
{
    return Detection{.window_end_us = 1'024'000,
                     .score = score,
                     .detector = detector,
                     .decision = decision,
                     .model_version = {.major = 0, .minor = 0, .patch = 0}};
}

/// Text written in line, for comparison.
std::string_view text()
{
    return std::string_view{line.data()};
}

} // namespace

ZTEST_SUITE(console_format, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_detection_line)
{
    const std::size_t length =
        format_detection(detection(Decision::Anomaly, 2.5F, DetectorType::Reference), line);

    constexpr std::string_view kExpected{"detection end_us=1024000 decision=anomaly "
                                         "score_milli=2500 detector=reference model=0.0.0"};
    zassert_true(text() == kExpected, "got: %s", line.data());
    zassert_equal(length, kExpected.size());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_names_of_the_decisions_and_the_detectors)
{
    (void)format_detection(detection(Decision::Normal, 0.25F, DetectorType::Ml), line);
    zassert_true(text().find(" decision=normal ") != std::string_view::npos, "got: %s",
                 line.data());
    zassert_true(text().find(" detector=ml ") != std::string_view::npos, "got: %s", line.data());

    (void)format_detection(detection(Decision::Normal, 0.25F, DetectorType::Baseline), line);
    zassert_true(text().find(" detector=baseline ") != std::string_view::npos, "got: %s",
                 line.data());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_score_is_rounded_to_thousandths)
{
    (void)format_detection(detection(Decision::Normal, 0.25F, DetectorType::Ml), line);
    zassert_true(text().find(" score_milli=250 ") != std::string_view::npos, "got: %s",
                 line.data());

    // 2.4996 x 1000 = 2499.6: rounded, not truncated.
    (void)format_detection(detection(Decision::Anomaly, 2.4996F, DetectorType::Ml), line);
    zassert_true(text().find(" score_milli=2500 ") != std::string_view::npos, "got: %s",
                 line.data());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_huge_score_saturates)
{
    (void)format_detection(detection(Decision::Anomaly, 1.0e12F, DetectorType::Ml), line);

    zassert_true(text().find(" score_milli=4294967295 ") != std::string_view::npos, "got: %s",
                 line.data());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_score_just_above_the_limit_saturates)
{
    // 4294967.5 x 1000 rounds to 4294967296.0F, one above the largest uint32_t: converting it
    // to an integer is undefined behaviour, so it must saturate before the conversion.
    (void)format_detection(detection(Decision::Anomaly, 4294967.5F, DetectorType::Ml), line);

    zassert_true(text().find(" score_milli=4294967295 ") != std::string_view::npos, "got: %s",
                 line.data());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_health_line)
{
    const Health record{
        .uptime_us = 5'000'000,
        .activity = {.samples_acquired = 5'000,
                     .samples_lost = 1,
                     .windows_processed = 9,
                     .detections_published = 8,
                     .log_messages_dropped = 2,
                     .publications_dropped = 3},
        .errors = {.sensor = 4, .acquisition = 5, .detector = 6, .transport = 7, .log = 8},
        .model_version = {.major = 1, .minor = 2, .patch = 3},
        .state = OperatingState::Running};

    const std::size_t length = format_health(record, line);

    constexpr std::string_view kExpected{
        "health uptime_us=5000000 state=running samples_acquired=5000 samples_lost=1 "
        "windows_processed=9 detections_published=8 log_messages_dropped=2 "
        "publications_dropped=3 errors_sensor=4 errors_acquisition=5 errors_detector=6 "
        "errors_transport=7 errors_log=8 model=1.2.3"};
    zassert_true(text() == kExpected, "got: %s", line.data());
    zassert_equal(length, kExpected.size());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_names_of_the_states)
{
    constexpr std::array<std::pair<OperatingState, std::string_view>, 4> kStates{{
        {OperatingState::Initializing, " state=initializing "},
        {OperatingState::Running, " state=running "},
        {OperatingState::Degraded, " state=degraded "},
        {OperatingState::Fault, " state=fault "},
    }};
    for (const auto& [state, expected] : kStates)
    {
        Health record{};
        record.state = state;
        (void)format_health(record, line);
        zassert_true(text().find(expected) != std::string_view::npos, "got: %s", line.data());
    }
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_longest_health_line_fits)
{
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
    constexpr std::uint16_t kMax16 = std::numeric_limits<std::uint16_t>::max();
    const Health record{.uptime_us = std::numeric_limits<std::uint64_t>::max(),
                        .activity = {kMax, kMax, kMax, kMax, kMax, kMax},
                        .errors = {kMax, kMax, kMax, kMax, kMax},
                        .model_version = {kMax16, kMax16, kMax16},
                        .state = OperatingState::Initializing};

    const std::size_t length = format_health(record, line);

    zassert_true(length > 0U, "the longest health line does not fit in kLineBufferSize");
    zassert_true(length < kLineBufferSize);
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_line_too_small_gives_an_empty_string)
{
    std::array<char, 16> small{};
    small.fill('x');

    const std::size_t length =
        format_detection(detection(Decision::Normal, 0.25F, DetectorType::Ml), small);

    zassert_equal(length, 0U);
    zassert_equal(small[0], '\0', "a truncated line was left in the buffer");
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_format, test_empty_buffer_is_not_written)
{
    zassert_equal(format_health(Health{}, std::span<char>{}), 0U);
}

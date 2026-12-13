/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_format.cpp
 * @brief Text lines of the console transport.
 */

#include "adapters/zephyr/console_format.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "ports/detection.hpp"
#include "ports/health.hpp"
#include "ports/operating_state.hpp"

namespace
{

/// Units of score_milli per unit of score: the score is published in thousandths.
constexpr float kScoreScale = 1000.0F;

/// @return Name of @p decision in the console lines.
const char* decision_name(ef::Decision decision)
{
    const char* string = "unknown";

    // No default: the compiler reports any value left unhandled.
    switch (decision)
    {
        case ef::Decision::Anomaly:
            string = "anomaly";
            break;

        case ef::Decision::Normal:
            string = "normal";
            break;
    }

    return string;
}

/// @return Name of @p detector in the console lines.
const char* detector_name(ef::DetectorType detector)
{
    const char* string = "unknown";

    // No default: the compiler reports any value left unhandled.
    switch (detector)
    {
        case ef::DetectorType::Baseline:
            string = "baseline";
            break;

        case ef::DetectorType::Ml:
            string = "ml";
            break;

        case ef::DetectorType::Reference:
            string = "reference";
            break;
    }

    return string;
}

/// @return Name of @p state in the console lines.
const char* state_name(ef::OperatingState state)
{
    const char* string = "unknown";

    // No default: the compiler reports any value left unhandled.
    switch (state)
    {
        case ef::OperatingState::Degraded:
            string = "degraded";
            break;

        case ef::OperatingState::Fault:
            string = "fault";
            break;

        case ef::OperatingState::Initializing:
            string = "initializing";
            break;

        case ef::OperatingState::Running:
            string = "running";
            break;
    }

    return string;
}

/// @return @p score x kScoreScale, rounded to the nearest, saturating at the largest uint32_t.
std::uint32_t score_milli(float score)
{
    const float score_milli = std::round(score * kScoreScale);
    std::uint32_t result = std::numeric_limits<std::uint32_t>::max();

    if ((score_milli) < std::numeric_limits<std::uint32_t>::max())
    {
        result = static_cast<std::uint32_t>(score_milli);
    }

    return result;
}

} // namespace

namespace ef::adapter::zephyr
{

/// @relation(SW-TCON-001, scope=function)
std::size_t format_detection(const Detection& record, std::span<char> line)
{
    std::size_t length = 0;

    if (!line.empty())
    {
        const int written = std::snprintf(
            line.data(), line.size(),
            "detection end_us=%llu decision=%s score_milli=%lu detector=%s model=%u.%u.%u",
            static_cast<unsigned long long>(record.window_end_us), decision_name(record.decision),
            static_cast<unsigned long>(score_milli(record.score)), detector_name(record.detector),
            record.model_version.major, record.model_version.minor, record.model_version.patch);

        if ((written >= 0) && (static_cast<std::size_t>(written) < line.size()))
        {
            length = static_cast<std::size_t>(written);
        }
        else
        {
            line[0] = '\0';
        }
    }

    return length;
}

/// @relation(SW-TCON-001, scope=function)
std::size_t format_health(const Health& record, std::span<char> line)
{
    std::size_t length = 0;

    if (!line.empty())
    {

        const int written = std::snprintf(
            line.data(), line.size(),
            "health uptime_us=%llu state=%s samples_acquired=%lu samples_lost=%lu "
            "windows_processed=%lu detections_published=%lu log_messages_dropped=%lu "
            "publications_dropped=%lu errors_sensor=%lu errors_acquisition=%lu "
            "errors_detector=%lu errors_transport=%lu errors_log=%lu model=%u.%u.%u",
            static_cast<unsigned long long>(record.uptime_us), state_name(record.state),
            static_cast<unsigned long>(record.activity.samples_acquired),
            static_cast<unsigned long>(record.activity.samples_lost),
            static_cast<unsigned long>(record.activity.windows_processed),
            static_cast<unsigned long>(record.activity.detections_published),
            static_cast<unsigned long>(record.activity.log_messages_dropped),
            static_cast<unsigned long>(record.activity.publications_dropped),
            static_cast<unsigned long>(record.errors.sensor),
            static_cast<unsigned long>(record.errors.acquisition),
            static_cast<unsigned long>(record.errors.detector),
            static_cast<unsigned long>(record.errors.transport),
            static_cast<unsigned long>(record.errors.log), record.model_version.major,
            record.model_version.minor, record.model_version.patch);

        if ((written >= 0) && (static_cast<std::size_t>(written) < line.size()))
        {
            length = static_cast<std::size_t>(written);
        }
        else
        {
            line[0] = '\0';
        }
    }

    return length;
}

} // namespace ef::adapter::zephyr

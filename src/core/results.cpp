/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file results.cpp
 * @brief Detection records and their publication.
 */
#include <limits>

#include "core/results.hpp"

namespace ef::core
{

Results::Results(Transport& transport) : transport_(transport) {}

/// @relation(SW-RES-001, scope=function)
/// @relation(SW-RES-002, scope=function)
void Results::publish(const WindowInfo& info, const DetectorResult& result,
                      const Detector& detector)
{
    Detection detection_status{.window_end_us = info.end_us,
                               .score = result.score,
                               .detector = detector.type(),
                               .decision = result.decision,
                               .model_version = detector.model_version()};

    transport_.publish(detection_status);

    if (published_count_ < std::numeric_limits<std::uint32_t>::max())
    {
        published_count_++;
    }
}

/// @relation(SW-RES-002, scope=function)
std::uint32_t Results::published_count() const
{
    return published_count_;
}

/// @relation(SW-RES-002, scope=function)
std::uint32_t Results::dropped_count() const
{
    return transport_.dropped_count();
}

} // namespace ef::core

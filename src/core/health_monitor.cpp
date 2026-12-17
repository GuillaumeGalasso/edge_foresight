/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file health_monitor.cpp
 * @brief Health component: record built from the core and the ports, published.
 */

#include "core/health_monitor.hpp"

#include "core/saturating.hpp"

namespace ef::core
{

HealthMonitor::HealthMonitor(const Clock& clock, const Log& log, Transport& transport)
    : clock_(clock), log_(log), transport_(transport)
{
}

// TODO: ton code (ticket 14, step 2). This body only makes the tests build.
/// @relation(SW-DIAG-002, scope=function)
Health HealthMonitor::record(const CoreStatus& status) const
{
    (void)status;
    return Health{
        .uptime_us = static_cast<std::uint64_t>(clock_.now_us().count()),
        .activity =
            {
                .samples_acquired = status.acquisition.collector.samples_acquired,
                .samples_lost = saturating_add(status.acquisition.collector.sequence_gaps,
                                               status.acquisition.collector.overflow_drops),
                .windows_processed = status.windows_processed,
                .detections_published = status.detections_published,
                .log_messages_dropped = log_.dropped_count(),
                .publications_dropped = transport_.dropped_count(),
            },
        .errors =
            {
                .sensor = saturating_add(status.acquisition.collector.read_errors,
                                         status.acquisition.silences),
                .acquisition = saturating_add(status.acquisition.collector.gap_events,
                                              status.acquisition.collector.overflow_episodes),
                .detector = status.detection_errors,
                .transport = 0,
                .log = 0,
            },
        .model_version = status.model_version,
        .state = status.state};
}

/// @relation(SW-HLTH-003, scope=function)
/// @relation(SW-HLTH-004, scope=function)
void HealthMonitor::publish(const CoreStatus& status)
{
    const Health health_status = record(status);
    transport_.publish(health_status);
}

} // namespace ef::core

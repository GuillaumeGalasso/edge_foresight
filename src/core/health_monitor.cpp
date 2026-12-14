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

// TODO: ton code (ticket 13, step 3). These bodies only make the tests build.

HealthMonitor::HealthMonitor(const Clock& clock, const Log& log, Transport& transport)
{
    (void)clock;
    (void)log;
    (void)transport;
}

/// @relation(SW-HLTH-003, scope=function)
/// @relation(SW-HLTH-004, scope=function)
void HealthMonitor::publish(const CoreStatus& status)
{
    (void)status;
}

} // namespace ef::core

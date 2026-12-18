/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_health_monitor.cpp
 * @brief Unit tests of the health component: one record per call, uptime,
 *        mapping of the counters, saturated sums, losses of the ports.
 */

#include <chrono>
#include <cstdint>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/health_monitor.hpp"
#include "core/saturating.hpp"
#include "fakes/fake_clock.hpp"
#include "fakes/fake_log.hpp"
#include "fakes/fake_transport.hpp"
#include "ports/health.hpp"
#include "ports/model_version.hpp"
#include "ports/operating_state.hpp"
#include "ports/status.hpp"

using ef::Health;
using ef::ModelVersion;
using ef::OperatingState;
using ef::Status;
using ef::core::AcquisitionCounters;
using ef::core::CollectorCounters;
using ef::core::CoreStatus;
using ef::core::HealthMonitor;
using ef::core::kCounterMax;
using ef::test::FakeClock;
using ef::test::FakeLog;
using ef::test::FakeTransport;

namespace
{

static_assert(!std::is_copy_constructible_v<HealthMonitor>);
static_assert(!std::is_copy_assignable_v<HealthMonitor>);

/// Status with a distinct value in every field, to catch a field mapped to the wrong place.
constexpr CoreStatus kStatus{
    .acquisition = AcquisitionCounters{.collector = CollectorCounters{.sequence_gaps = 3,
                                                                      .overflow_drops = 4,
                                                                      .read_errors = 5,
                                                                      .samples_received = 1'000,
                                                                      .samples_acquired = 1'001,
                                                                      .gap_events = 6,
                                                                      .overflow_episodes = 7},
                                       .silences = 8},
    .windows_processed = 9,
    .detection_errors = 10,
    .detections_published = 11,
    .model_version = ModelVersion{.major = 1, .minor = 2, .patch = 3},
    .state = OperatingState::Degraded};

/// Ports and health component of one test.
struct Rig
{
    FakeClock clock;
    FakeLog log;
    FakeTransport transport;
    HealthMonitor monitor{clock, log, transport};
};

/// Publishes @p status and returns the record received by the transport.
const Health& publish(Rig& rig, const CoreStatus& status)
{
    rig.monitor.publish(status);
    return rig.transport.last_health();
}

} // namespace

ZTEST_SUITE(health_monitor, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-HLTH-004, scope=function)
ZTEST(health_monitor, test_each_call_publishes_one_record)
{
    Rig rig;

    rig.monitor.publish(kStatus);
    zassert_equal(rig.transport.health_count(), 1U);

    rig.monitor.publish(kStatus);
    zassert_equal(rig.transport.health_count(), 2U);
    zassert_equal(rig.transport.detection_count(), 0U, "a detection record was published");
}

/// @relation(SW-HLTH-003, scope=function)
ZTEST(health_monitor, test_uptime_is_read_from_the_clock)
{
    Rig rig;
    zassert_equal(rig.clock.advance(std::chrono::seconds{5}), Status::Ok);

    const Health& record = publish(rig, kStatus);

    zassert_equal(record.uptime_us, 5'000'000U);
}

/// @relation(SW-HLTH-001, scope=function)
/// @relation(SW-HLTH-003, scope=function)
ZTEST(health_monitor, test_counters_of_the_core_are_mapped_to_the_record)
{
    Rig rig;

    const Health& record = publish(rig, kStatus);

    zassert_equal(record.activity.samples_acquired, 1'001U, "not the saturating count");
    zassert_equal(record.activity.samples_lost, 3U + 4U, "gaps + overflow drops");
    zassert_equal(record.activity.windows_processed, 9U);
    zassert_equal(record.activity.detections_published, 11U);
    zassert_equal(record.errors.sensor, 5U + 8U, "read errors + silences");
    zassert_equal(record.errors.acquisition, 6U + 7U, "gap events + overflow episodes");
    zassert_equal(record.errors.detector, 10U);
    zassert_equal(record.errors.transport, 0U);
    zassert_equal(record.errors.log, 0U);
}

/// @relation(SW-HLTH-003, scope=function)
ZTEST(health_monitor, test_state_and_model_version_are_copied)
{
    Rig rig;

    const Health& record = publish(rig, kStatus);

    zassert_equal(record.state, OperatingState::Degraded);
    zassert_equal(record.model_version.major, 1U);
    zassert_equal(record.model_version.minor, 2U);
    zassert_equal(record.model_version.patch, 3U);
}

/// @relation(SW-HLTH-001, scope=function)
ZTEST(health_monitor, test_losses_of_the_ports_are_read_from_the_ports)
{
    Rig rig;
    rig.log.set_dropped_count(12);
    rig.transport.set_dropped_count(13);

    const Health& record = publish(rig, kStatus);

    zassert_equal(record.activity.log_messages_dropped, 12U);
    zassert_equal(record.activity.publications_dropped, 13U);
}

/// @relation(SW-HLTH-002, scope=function)
ZTEST(health_monitor, test_sums_saturate_instead_of_wrapping)
{
    Rig rig;
    CoreStatus status = kStatus;
    status.acquisition.collector.sequence_gaps = kCounterMax - 1U;
    status.acquisition.collector.overflow_drops = 10U;
    status.acquisition.collector.read_errors = kCounterMax;
    status.acquisition.silences = 1U;
    status.acquisition.collector.gap_events = kCounterMax;
    status.acquisition.collector.overflow_episodes = kCounterMax;

    const Health& record = publish(rig, status);

    zassert_equal(record.activity.samples_lost, kCounterMax);
    zassert_equal(record.errors.sensor, kCounterMax);
    zassert_equal(record.errors.acquisition, kCounterMax);
}

// ---- Record on demand, for the diagnostic shell ----

/// @relation(SW-DIAG-002, scope=function)
ZTEST(health_monitor, test_record_publishes_nothing)
{
    Rig rig;

    (void)rig.monitor.record(kStatus);

    zassert_equal(rig.transport.health_count(), 0U);
}

/// @relation(SW-DIAG-002, scope=function)
ZTEST(health_monitor, test_record_is_the_published_record)
{
    Rig rig;
    zassert_equal(rig.clock.advance(std::chrono::seconds{7}), Status::Ok);
    rig.log.set_dropped_count(12);
    rig.transport.set_dropped_count(13);

    const Health record = rig.monitor.record(kStatus);
    const Health& published = publish(rig, kStatus);

    zassert_equal(record.uptime_us, published.uptime_us);
    zassert_equal(record.uptime_us, 7'000'000U);
    zassert_equal(record.activity.samples_acquired, published.activity.samples_acquired);
    zassert_equal(record.activity.samples_lost, published.activity.samples_lost);
    zassert_equal(record.activity.windows_processed, published.activity.windows_processed);
    zassert_equal(record.activity.detections_published, published.activity.detections_published);
    zassert_equal(record.activity.log_messages_dropped, 12U);
    zassert_equal(record.activity.publications_dropped, 13U);
    zassert_equal(record.errors.sensor, published.errors.sensor);
    zassert_equal(record.errors.acquisition, published.errors.acquisition);
    zassert_equal(record.errors.detector, published.errors.detector);
    zassert_equal(record.errors.transport, published.errors.transport);
    zassert_equal(record.errors.log, published.errors.log);
    zassert_equal(record.model_version.major, published.model_version.major);
    zassert_equal(record.model_version.minor, published.model_version.minor);
    zassert_equal(record.model_version.patch, published.model_version.patch);
    zassert_equal(record.state, OperatingState::Degraded);
}

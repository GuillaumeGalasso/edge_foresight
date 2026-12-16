/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_application.cpp
 * @brief Unit tests of the application: start-up sequence and its failures,
 *        one detection per window, silent sensor, link, recovery, log, and the
 *        split between the acquisition side and the processing side, status,
 *        recovery requested from another thread.
 */

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/application.hpp"
#include "core/core_status.hpp"
#include "core/state_machine.hpp"
#include "fakes/fake_clock.hpp"
#include "fakes/fake_log.hpp"
#include "fakes/fake_sensor.hpp"
#include "fakes/fake_transport.hpp"
#include "ports/detection.hpp"
#include "ports/log.hpp"
#include "ports/operating_state.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using ef::Decision;
using ef::DetectorType;
using ef::OperatingState;
using ef::Sample;
using ef::SensorConfig;
using ef::Severity;
using ef::Status;
using ef::core::Application;
using ef::core::ApplicationConfig;
using ef::core::CoreStatus;
using ef::core::StateEvent;
using ef::test::FakeClock;
using ef::test::FakeLog;
using ef::test::FakeSensor;
using ef::test::FakeTransport;

// Owns the acquisition, the detector and the results, wired together: not copyable.
static_assert(!std::is_copy_constructible_v<Application>);
static_assert(!std::is_copy_assignable_v<Application>);

namespace
{

constexpr ApplicationConfig kConfig{
    .acquisition = {.sensor = SensorConfig{.frequency_hz = 1'000, .range_g = 2},
                    .window = {.length = 1'024, .hop = 512},
                    .silence_periods = 100},
    .threshold_mg = 20.0F};

/// Silence time-out of kConfig: 100 periods of 1 ms.
constexpr std::chrono::microseconds kSilence{100'000};

/// The ports and the application of one test; too large for a test stack.
struct Rig
{
    FakeSensor sensor;
    FakeClock clock;
    FakeLog log;
    FakeTransport transport;
    Application app{sensor, clock, log, transport};
};

/// Samples loaded into the fake sensor.
std::array<Sample, 2'048> samples;

/// Loads 2048 samples vibrating by +/- @p amplitude_mg on X around gravity on Z.
void load_vibration(FakeSensor& sensor, std::int16_t amplitude_mg)
{
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const int sign = ((i % 2U) == 0U) ? 1 : -1;
        samples[i] = Sample{.seq_num = static_cast<std::uint32_t>(i),
                            .accel_x_mg = static_cast<std::int16_t>(sign * amplitude_mg),
                            .accel_y_mg = 0,
                            .accel_z_mg = 1'000};
    }
    sensor.load(std::span<const Sample>{samples.data(), samples.size()});
}

/// One step of both threads on the test thread: acquire(), process(), then once more acquire()
/// in Fault, which applies a stop that process() requested (nothing to do otherwise).
void step(Rig& rig)
{
    rig.app.acquire();
    rig.app.process();
    if (rig.app.state() == OperatingState::Fault)
    {
        rig.app.acquire();
    }
}

/// Calls step() until the sensor has nothing left, then once more.
void run(Rig& rig)
{
    for (std::size_t call = 0; (call < 100U) && (rig.sensor.remaining() > 0U); ++call)
    {
        step(rig);
    }
    step(rig);
}

/// Calls acquire() until the sensor has nothing left, then once more.
void acquire_all(Rig& rig)
{
    for (std::size_t call = 0; (call < 100U) && (rig.sensor.remaining() > 0U); ++call)
    {
        rig.app.acquire();
    }
    rig.app.acquire();
}

} // namespace

ZTEST_SUITE(application, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_start_up_enters_running)
{
    static Rig rig;

    zassert_equal(rig.app.start(kConfig), Status::Ok);

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.last_event(), StateEvent::StartupSucceeded);
    zassert_equal(rig.app.state_changes(), 1U);
    zassert_true(rig.sensor.started());
    zassert_equal(rig.sensor.config().frequency_hz, 1'000U);
}

/// @relation(SW-APP-003, scope=function)
ZTEST(application, test_sensor_start_failure_enters_fault)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);

    zassert_equal(rig.app.start(kConfig), Status::IoError);

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::SensorStartFailed);
    zassert_false(rig.sensor.started());
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_invalid_window_enters_fault_without_starting_the_sensor)
{
    static Rig rig;
    ApplicationConfig config = kConfig;
    config.acquisition.window.length = 0;

    zassert_equal(rig.app.start(config), Status::InvalidArgument);

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::InvalidConfiguration);
    zassert_false(rig.sensor.started());
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_invalid_threshold_enters_fault_and_stops_the_sensor)
{
    static Rig rig;
    ApplicationConfig config = kConfig;
    config.threshold_mg = -1.0F;

    zassert_equal(rig.app.start(config), Status::InvalidArgument);

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::InvalidConfiguration);
    zassert_false(rig.sensor.started(), "the sensor was left running");
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_link_down_at_start_up_enters_degraded)
{
    static Rig rig;
    rig.transport.set_connected(false);

    zassert_equal(rig.app.start(kConfig), Status::Ok);

    zassert_equal(rig.app.state(), OperatingState::Degraded);
    zassert_equal(rig.app.last_event(), StateEvent::LinkLost);
    zassert_equal(rig.app.state_changes(), 2U);
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_second_start_is_refused)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    zassert_equal(rig.app.start(kConfig), Status::InvalidArgument);

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.state_changes(), 1U);
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_each_window_gives_one_detection_record)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    run(rig);

    // 2048 samples, windows of 1024 every 512: windows at 0, 512 and 1024.
    zassert_equal(rig.transport.detection_count(), 3U);
    zassert_equal(rig.app.windows_processed(), 3U);
    const ef::Detection& record = rig.transport.last_detection();
    zassert_equal(record.decision, Decision::Normal, "3 mg of vibration under a 20 mg threshold");
    zassert_equal(record.detector, DetectorType::Reference);
    zassert_equal(record.window_end_us, 2'048U * 1'000U, "end of the window at 1024 + 1024 ms");
}

/// @relation(SW-APP-001, scope=function)
ZTEST(application, test_strong_vibration_is_published_as_an_anomaly)
{
    static Rig rig;
    load_vibration(rig.sensor, 50);
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    run(rig);

    zassert_equal(rig.transport.detection_count(), 3U);
    zassert_equal(rig.transport.last_detection().decision, Decision::Anomaly);
    zassert_equal(rig.transport.last_detection().score, 2.5F, "50 mg / 20 mg");
}

/// @relation(SW-APP-004, scope=function)
ZTEST(application, test_silent_sensor_enters_fault_and_stops_the_acquisition)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    run(rig);

    zassert_equal(rig.clock.advance(kSilence), Status::Ok);
    step(rig);

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::SensorSilent);
    zassert_false(rig.sensor.started(), "the sensor was left running");

    // Nothing more happens in Fault.
    const std::size_t published = rig.transport.detection_count();
    step(rig);
    zassert_equal(rig.transport.detection_count(), published);
    zassert_equal(rig.app.state(), OperatingState::Fault);
}

/// @relation(SW-APP-002, scope=function)
ZTEST(application, test_link_loss_and_return_switch_between_running_and_degraded)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    rig.transport.set_connected(false);
    step(rig);
    zassert_equal(rig.app.state(), OperatingState::Degraded);
    zassert_equal(rig.app.last_event(), StateEvent::LinkLost);

    // Detection goes on while degraded.
    load_vibration(rig.sensor, 3);
    run(rig);
    zassert_equal(rig.transport.detection_count(), 3U, "no detection while degraded");

    rig.transport.set_connected(true);
    step(rig);
    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.last_event(), StateEvent::LinkRestored);
}

/// @relation(SW-APP-005, scope=function)
ZTEST(application, test_recovery_restarts_the_start_up_sequence)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    zassert_equal(rig.app.state(), OperatingState::Fault);

    zassert_equal(rig.app.recover(), Status::Ok);

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.last_event(), StateEvent::StartupSucceeded);
    // Initializing to Fault, Fault to Initializing, Initializing to Running.
    zassert_equal(rig.app.state_changes(), 3U);
    zassert_true(rig.sensor.started());
}

/// @relation(SW-APP-005, scope=function)
ZTEST(application, test_recovery_after_a_silence_starts_again)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(kSilence), Status::Ok);
    step(rig);
    zassert_equal(rig.app.state(), OperatingState::Fault);

    zassert_equal(rig.app.recover(), Status::Ok);
    load_vibration(rig.sensor, 3);
    run(rig);

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.transport.detection_count(), 3U, "no detection after the recovery");
}

/// @relation(SW-APP-005, scope=function)
ZTEST(application, test_recovery_outside_fault_is_refused)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    zassert_equal(rig.app.recover(), Status::InvalidArgument);

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.state_changes(), 1U);
}

/// @relation(SW-APP-006, scope=function)
ZTEST(application, test_state_changes_are_logged_under_the_app_module)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);

    (void)rig.app.start(kConfig);

    zassert_true(rig.log.count(Severity::Error) >= 1U, "the entry into Fault was not an error");
    zassert_true(rig.log.last_module() == "app", "last message from %.*s",
                 static_cast<int>(rig.log.last_module().size()), rig.log.last_module().data());
}

// ---- Acquisition and processing sides (two threads) ----

/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_process_never_calls_the_sensor)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    rig.app.process();

    zassert_equal(rig.sensor.read_calls(), 0U, "process() read the sensor");
    zassert_equal(rig.sensor.remaining(), samples.size());
}

/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_acquire_collects_but_publishes_nothing)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    acquire_all(rig);

    zassert_equal(rig.sensor.remaining(), 0U, "acquire() did not collect every sample");
    zassert_equal(rig.transport.detection_count(), 0U, "acquire() published a record");
    zassert_equal(rig.app.windows_processed(), 0U);
    zassert_equal(rig.app.state_changes(), 1U, "acquire() changed the state");
}

/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_process_publishes_the_windows_collected_by_acquire)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    acquire_all(rig);

    rig.app.process();

    // 2048 samples, windows of 1024 every 512: three windows, all in one call.
    zassert_equal(rig.transport.detection_count(), 3U);
    zassert_equal(rig.app.windows_processed(), 3U);
}

/// @relation(SW-APP-004, scope=function)
/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_silence_seen_by_process_is_stopped_by_acquire)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(kSilence), Status::Ok);
    rig.app.acquire(); // detects the silence

    rig.app.process();

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::SensorSilent);
    zassert_true(rig.sensor.started(), "process() stopped the sensor itself");

    rig.app.acquire();

    zassert_false(rig.sensor.started(), "acquire() did not apply the stop");
    const std::size_t reads = rig.sensor.read_calls();
    rig.app.acquire();
    zassert_equal(rig.sensor.read_calls(), reads, "acquire() read a stopped sensor");
}

/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_acquire_does_nothing_when_the_start_failed)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);

    rig.app.acquire();

    zassert_equal(rig.sensor.read_calls(), 0U);
    zassert_equal(rig.app.state(), OperatingState::Fault);
}

// ---- Status of the core, for the health thread ----

/// @relation(SW-HLTH-001, scope=function)
/// @relation(SW-HLTH-003, scope=function)
ZTEST(application, test_status_before_start_is_initializing_and_empty)
{
    static Rig rig;

    const CoreStatus status = rig.app.status();

    zassert_equal(status.state, OperatingState::Initializing);
    zassert_equal(status.windows_processed, 0U);
    zassert_equal(status.detections_published, 0U);
    zassert_equal(status.acquisition.collector.samples_acquired, 0U);
    zassert_equal(rig.transport.health_count(), 0U, "status() published a record");
}

/// @relation(SW-HLTH-001, scope=function)
/// @relation(SW-HLTH-003, scope=function)
ZTEST(application, test_status_reports_the_work_of_both_sides)
{
    static Rig rig;
    load_vibration(rig.sensor, 3);
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    run(rig);

    const CoreStatus status = rig.app.status();

    zassert_equal(status.state, OperatingState::Running);
    zassert_equal(status.acquisition.collector.samples_acquired, samples.size());
    zassert_equal(status.windows_processed, 3U);
    zassert_equal(status.detections_published, 3U);
    zassert_equal(status.detection_errors, 0U);
    zassert_equal(status.model_version.major, 0U);
    zassert_equal(status.model_version.minor, 0U);
    zassert_equal(status.model_version.patch, 0U);
}

/// @relation(SW-HLTH-001, scope=function)
ZTEST(application, test_status_reports_the_silence_and_the_fault)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(kSilence), Status::Ok);
    step(rig);

    const CoreStatus status = rig.app.status();

    zassert_equal(status.state, OperatingState::Fault);
    zassert_equal(status.acquisition.silences, 1U, "silence not counted");
    zassert_equal(status.acquisition.collector.read_errors, 0U);
}

// ---- Recovery requested from another thread (diagnostic shell) ----

/// @relation(SW-DIAG-003, scope=function)
ZTEST(application, test_requested_recovery_waits_for_acquire)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);

    rig.app.request_recovery();

    zassert_equal(rig.app.state(), OperatingState::Fault, "recovered by the requesting thread");
    zassert_equal(rig.app.recovery_requests_handled(), 0U);
    zassert_false(rig.sensor.started());

    rig.app.acquire();

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.last_event(), StateEvent::StartupSucceeded);
    zassert_equal(rig.app.recovery_requests_handled(), 1U);
    zassert_true(rig.sensor.started());
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(application, test_no_request_no_recovery)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);

    rig.app.acquire();
    rig.app.acquire();

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.recovery_requests_handled(), 0U);
    zassert_false(rig.sensor.started());
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(application, test_failed_requested_recovery_stays_in_fault_and_is_handled)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    rig.sensor.fail_next_start(Status::IoError);

    rig.app.request_recovery();
    rig.app.acquire();

    zassert_equal(rig.app.state(), OperatingState::Fault);
    zassert_equal(rig.app.last_event(), StateEvent::SensorStartFailed);
    zassert_equal(rig.app.recovery_requests_handled(), 1U, "a failed recovery is handled too");
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(application, test_requested_recovery_outside_fault_is_handled_and_changes_nothing)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);

    rig.app.request_recovery();
    rig.app.acquire();

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.app.state_changes(), 1U);
    zassert_equal(rig.app.recovery_requests_handled(), 1U, "the request was left pending");
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(application, test_two_requests_before_acquire_are_handled_as_one)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);

    rig.app.request_recovery();
    rig.app.request_recovery();
    rig.app.acquire();
    rig.app.acquire();

    zassert_equal(rig.app.recovery_requests_handled(), 1U);
    zassert_equal(rig.app.state(), OperatingState::Running);
    // Initializing to Fault, Fault to Initializing, Initializing to Running: no second recovery.
    zassert_equal(rig.app.state_changes(), 3U);
}

/// @relation(SW-DIAG-003, scope=function)
/// @relation(SW-APP-007, scope=function)
ZTEST(application, test_requested_recovery_after_a_silence_applies_the_stop_first)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(kSilence), Status::Ok);
    rig.app.acquire(); // detects the silence
    rig.app.process(); // Fault, stop requested
    zassert_equal(rig.app.state(), OperatingState::Fault);

    rig.app.request_recovery();
    rig.app.acquire(); // the stop, then the recovery, in one call

    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_true(rig.sensor.started(), "the stop was applied after the recovery");
    zassert_equal(rig.app.recovery_requests_handled(), 1U);

    load_vibration(rig.sensor, 3);
    run(rig);
    zassert_equal(rig.app.state(), OperatingState::Running);
    zassert_equal(rig.transport.detection_count(), 3U, "no detection after the recovery");
}

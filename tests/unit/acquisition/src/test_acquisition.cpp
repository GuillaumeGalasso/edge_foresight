/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_acquisition.cpp
 * @brief Unit tests of the acquisition facade: one start and one stop for the
 *        whole component, configuration check, end-to-end path from the sensor
 *        to the windows, and what the facade exposes to the application.
 *
 * The facade owns a ring buffer of the firmware size: each test uses a
 * file-scope facade, stopped after the test.
 */

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition.hpp"
#include "core/acquisition_types.hpp"
#include "fakes/fake_clock.hpp"
#include "fakes/fake_log.hpp"
#include "fakes/fake_sensor.hpp"
#include "ports/log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using namespace std::chrono_literals;
using ef::Sample;
using ef::SensorConfig;
using ef::Severity;
using ef::Status;
using ef::core::Acquisition;
using ef::core::AcquisitionConfig;
using ef::core::kMaxWindowLength;
using ef::core::SensorFault;
using ef::core::WindowInfo;
using ef::test::FakeClock;
using ef::test::FakeLog;
using ef::test::FakeSensor;

// Owns the ring buffer and the parts wired to it: a copy would leave them pointing to the original.
static_assert(!std::is_copy_constructible_v<Acquisition>);
static_assert(!std::is_copy_assignable_v<Acquisition>);

namespace
{

constexpr SensorConfig kSensorConfig{.frequency_hz = 1'000, .range_g = 2};
constexpr AcquisitionConfig kConfig{
    .sensor = kSensorConfig, .window = {.length = 1'024, .hop = 512}, .silence_periods = 100};

/// Silence time-out of kConfig: 100 periods of 1 ms.
constexpr std::chrono::microseconds kSilence{100'000};

FakeSensor sensor;
FakeClock fake_clock;
FakeLog fake_log;
Acquisition acquisition{sensor, fake_clock, fake_log};

/// Samples loaded into the fake sensor.
std::array<Sample, 4'096> samples;

/// Window buffer of the largest window.
std::array<Sample, kMaxWindowLength> window;

/// Loads @p count consecutive samples numbered from @p first into the fake sensor.
void load_consecutive(std::uint32_t first, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        samples[i] = Sample{.seq_num = first + static_cast<std::uint32_t>(i),
                            .accel_x_mg = 0,
                            .accel_y_mg = 0,
                            .accel_z_mg = 1'000};
    }
    sensor.load(std::span<const Sample>{samples.data(), count});
}

/// Calls collect() until the sensor has nothing left.
void collect_all()
{
    for (std::size_t call = 0; (call < 100U) && (sensor.remaining() > 0U); ++call)
    {
        (void)acquisition.collect();
    }
}

void reset(void* /*fixture*/)
{
    (void)acquisition.stop();
    fake_log.clear();
}

} // namespace

ZTEST_SUITE(acquisition, nullptr, nullptr, reset, reset, nullptr);

/// @relation(SW-ACQ-004, scope=function)
ZTEST(acquisition, test_invalid_window_is_refused_before_the_sensor_starts)
{
    AcquisitionConfig config = kConfig;
    config.window.hop = 0;

    zassert_equal(acquisition.start(config), Status::InvalidArgument);

    zassert_false(acquisition.running());
    zassert_false(sensor.started(), "the sensor was started for a refused configuration");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(acquisition, test_sensor_start_failure_leaves_everything_stopped)
{
    sensor.fail_next_start(Status::IoError);

    zassert_equal(acquisition.start(kConfig), Status::IoError);

    zassert_false(acquisition.running());
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(acquisition, test_second_start_is_refused)
{
    zassert_equal(acquisition.start(kConfig), Status::Ok);

    zassert_equal(acquisition.start(kConfig), Status::InvalidArgument);

    zassert_true(acquisition.running());
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(acquisition, test_stop_stops_the_sensor_and_can_be_repeated)
{
    zassert_equal(acquisition.start(kConfig), Status::Ok);

    zassert_equal(acquisition.stop(), Status::Ok);
    zassert_equal(acquisition.stop(), Status::Ok);

    zassert_false(acquisition.running());
    zassert_false(sensor.started());
}

/// @relation(SW-ACQ-004, scope=function)
/// @relation(SW-ACQ-007, scope=function)
ZTEST(acquisition, test_sensor_samples_come_out_as_overlapping_timestamped_windows)
{
    zassert_equal(fake_clock.advance(5s), Status::Ok);
    // The clock is shared by the tests: take the origin as it is, not as 5 s.
    const auto origin_us = static_cast<std::uint64_t>(fake_clock.now_us().count());
    load_consecutive(0, 2'048);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    WindowInfo info{};
    bool ready = false;

    // 2048 samples, windows of 1024 every 512: windows at 0, 512 and 1024.
    for (const std::uint32_t first : {0U, 512U, 1'024U})
    {
        zassert_equal(acquisition.next_window(window, info, ready), Status::Ok);
        zassert_true(ready, "window at %u", first);
        zassert_equal(info.first_seq, first);
        zassert_equal(window[0].seq_num, first);
        zassert_false(info.degraded());
        // The window ends with sample first + 1023: first + 1024 periods of 1 ms after the start.
        zassert_equal(info.end_us, origin_us + ((first + 1'024U) * 1'000U));
    }
    zassert_equal(acquisition.next_window(window, info, ready), Status::Ok);
    zassert_false(ready);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(acquisition, test_restart_drops_the_samples_of_the_previous_run)
{
    load_consecutive(0, 600);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    zassert_equal(acquisition.stop(), Status::Ok);

    load_consecutive(10'000, 1'024);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    WindowInfo info{};
    bool ready = false;

    zassert_equal(acquisition.next_window(window, info, ready), Status::Ok);
    zassert_true(ready);
    zassert_equal(window[0].seq_num, 10'000U, "a sample of the previous run is in the window");
    zassert_false(info.degraded(), "the restart was counted as a loss");
    // The first sample of the new run is the new reference: 1024 periods of 1 ms after the start.
    zassert_equal(info.end_us,
                  static_cast<std::uint64_t>(fake_clock.now_us().count()) + (1'024U * 1'000U),
                  "the time reference of the previous run was kept");
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(acquisition, test_counters_fault_and_high_watermark_are_exposed)
{
    load_consecutive(0, 100);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    sensor.fail_on_read(sensor.read_calls() + 1U, Status::IoError);

    zassert_equal(acquisition.collect(), Status::IoError);

    zassert_equal(acquisition.fault(), SensorFault::IoError);
    zassert_true(acquisition.counters().collector.read_errors >= 1U);
    zassert_true(acquisition.high_watermark() >= 100U);
}

ZTEST(acquisition, test_messages_are_logged_under_the_acquisition_module)
{
    zassert_equal(acquisition.start(kConfig), Status::Ok);

    zassert_true(fake_log.total() >= 1U, "start not logged");
    zassert_true(fake_log.last_module() == "acquisition");
    zassert_equal(fake_log.last_severity(), Severity::Info);
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_invalid_silence_time_out_is_refused_before_the_sensor_starts)
{
    AcquisitionConfig config = kConfig;
    config.silence_periods = 0;

    zassert_equal(acquisition.start(config), Status::InvalidArgument);

    zassert_false(sensor.started(), "the sensor was started for an invalid configuration");
    zassert_false(acquisition.running());
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_short_pause_is_not_a_silence)
{
    load_consecutive(0, 100);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    const std::uint32_t before = acquisition.counters().silences;

    zassert_equal(fake_clock.advance(kSilence - std::chrono::microseconds{1}), Status::Ok);
    (void)acquisition.collect();

    zassert_equal(acquisition.fault(), SensorFault::None);
    zassert_equal(acquisition.counters().silences, before);
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_no_sample_for_the_time_out_is_a_silence)
{
    load_consecutive(0, 100);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    fake_log.clear();
    // Cumulative since construction: the acquisition is shared by the tests.
    const std::uint32_t before = acquisition.counters().silences;

    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();

    zassert_equal(acquisition.fault(), SensorFault::Silent);
    zassert_equal(acquisition.counters().silences, before + 1U);
    zassert_equal(fake_log.count(Severity::Warning), 1U, "the silence was not logged as a warning");

    // Still silent: neither counted nor logged again.
    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();
    zassert_equal(acquisition.counters().silences, before + 1U, "one episode counted twice");
    zassert_equal(fake_log.total(), 1U, "logged at every collect()");
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_silence_is_counted_from_the_start)
{
    load_consecutive(0, 0);
    zassert_equal(acquisition.start(kConfig), Status::Ok);

    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();

    zassert_equal(acquisition.fault(), SensorFault::Silent, "a sensor silent from the start");
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_samples_again_end_the_silence)
{
    load_consecutive(0, 100);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    collect_all();
    const std::uint32_t before = acquisition.counters().silences;
    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();
    zassert_equal(acquisition.fault(), SensorFault::Silent);
    fake_log.clear();

    load_consecutive(100, 10);
    (void)acquisition.collect();

    zassert_equal(acquisition.fault(), SensorFault::None);
    zassert_equal(fake_log.count(Severity::Info), 1U, "the end of the silence was not logged");

    // A new silence is a new episode.
    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();
    zassert_equal(acquisition.counters().silences, before + 2U);
}

/// @relation(SW-ACQ-006, scope=function)
ZTEST(acquisition, test_restart_forgets_the_silence)
{
    load_consecutive(0, 0);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    zassert_equal(fake_clock.advance(kSilence), Status::Ok);
    (void)acquisition.collect();
    zassert_equal(acquisition.fault(), SensorFault::Silent);
    zassert_equal(acquisition.stop(), Status::Ok);

    load_consecutive(0, 0);
    zassert_equal(acquisition.start(kConfig), Status::Ok);
    (void)acquisition.collect();

    zassert_equal(acquisition.fault(), SensorFault::None,
                  "the silence of the previous run was kept");
}

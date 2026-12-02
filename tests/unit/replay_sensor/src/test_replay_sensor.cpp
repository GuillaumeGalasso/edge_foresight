/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_replay_sensor.cpp
 * @brief Unit tests of the replay sensor adapter: data rate, numbering,
 *        configuration check, end of dataset and injected faults.
 *
 * The replay is paced by a fake clock: each test advances the time and checks
 * exactly which samples are due: a sample is due once the time of its sequence
 * number has passed, so the samples missing from a recording let their periods
 * pass. Recordings are those of tests/data (1 kHz, 2 g, 2000 samples; "gap"
 * lacks the 10 samples 500 to 509), plus a short recording defined here whose
 * numbering does not start at 0.
 */

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include <zephyr/ztest.h>

#include "adapters/replay/replay_sensor.hpp"
#include "fakes/fake_clock.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"
#include "recordings/gap.hpp"
#include "recordings/normal.hpp"

using namespace std::chrono_literals;
using ef::Sample;
using ef::SensorConfig;
using ef::Status;
using ef::adapter::replay::AtEnd;
using ef::adapter::replay::Fault;
using ef::adapter::replay::Recording;
using ef::adapter::replay::ReplayConfig;
using ef::adapter::replay::ReplaySensor;
using ef::recordings::kGap;
using ef::recordings::kNormal;
using ef::test::FakeClock;

namespace
{

constexpr SensorConfig kConfig{.frequency_hz = 1'000, .range_g = 2};
constexpr ReplayConfig kStopAtEnd{
    .at_end = AtEnd::Stop, .fault = Fault::None, .respond_samples = 0};
constexpr ReplayConfig kRestartAtEnd{
    .at_end = AtEnd::Restart, .fault = Fault::None, .respond_samples = 0};

/// Five samples numbered from 1234, as a capture taken mid-acquisition would be.
constexpr std::array<Sample, 5> kOffsetSamples{{
    {.seq_num = 1234, .accel_x_mg = 1, .accel_y_mg = 2, .accel_z_mg = 1000},
    {.seq_num = 1235, .accel_x_mg = 3, .accel_y_mg = 4, .accel_z_mg = 1001},
    {.seq_num = 1236, .accel_x_mg = 5, .accel_y_mg = 6, .accel_z_mg = 1002},
    {.seq_num = 1237, .accel_x_mg = 7, .accel_y_mg = 8, .accel_z_mg = 1003},
    {.seq_num = 1238, .accel_x_mg = 9, .accel_y_mg = 10, .accel_z_mg = 1004},
}};
constexpr Recording kOffset{.samples = kOffsetSamples, .frequency_hz = 1'000, .range_g = 2};

/// Buffer large enough to drain any test in one call.
std::array<Sample, 4'096> buffer;

/// Reads once into the shared buffer; returns the number of samples read.
std::size_t read_all(ReplaySensor& sensor)
{
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    return count;
}

/// Checks that each delivered sequence number follows the previous one by one.
void check_consecutive(std::span<const Sample> samples)
{
    for (std::size_t i = 1; i < samples.size(); ++i)
    {
        const std::uint32_t step = samples[i].seq_num - samples[i - 1].seq_num;
        zassert_equal(step, 1U, "sample %zu: step %u", i, step);
    }
}

} // namespace

ZTEST_SUITE(replay_sensor, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_delivers_the_samples_due_at_the_recording_rate)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);

    zassert_equal(read_all(sensor), 0U, "no sample is due at start");

    zassert_equal(clock.advance(10ms), Status::Ok);
    zassert_equal(read_all(sensor), 10U);

    // Partial periods are rounded down: 2.5 ms gives 2 samples.
    zassert_equal(clock.advance(2'500us), Status::Ok);
    zassert_equal(read_all(sensor), 2U);
}

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_delivers_the_recorded_values_in_order)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(20ms), Status::Ok);

    const std::size_t count = read_all(sensor);

    zassert_equal(count, 20U);
    for (std::size_t i = 0; i < count; ++i)
    {
        zassert_equal(buffer[i].accel_x_mg, kNormal.samples[i].accel_x_mg);
        zassert_equal(buffer[i].accel_y_mg, kNormal.samples[i].accel_y_mg);
        zassert_equal(buffer[i].accel_z_mg, kNormal.samples[i].accel_z_mg);
    }
    check_consecutive({buffer.data(), count});
}

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_due_samples_beyond_the_buffer_come_on_the_next_reads)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(10ms), Status::Ok);

    std::array<Sample, 4> small{};
    std::size_t count = 0;
    zassert_equal(sensor.read(small, count), Status::Ok);
    zassert_equal(count, 4U);
    zassert_equal(sensor.read(small, count), Status::Ok);
    zassert_equal(count, 4U);
    zassert_equal(sensor.read(small, count), Status::Ok);
    zassert_equal(count, 2U);
}

/// @relation(SW-RPL-004, scope=function)
ZTEST(replay_sensor, test_recording_rate_and_range_are_accepted)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};

    zassert_equal(sensor.start(kConfig), Status::Ok);
}

/// @relation(SW-RPL-004, scope=function)
ZTEST(replay_sensor, test_other_rate_is_refused)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};

    zassert_equal(sensor.start({.frequency_hz = 3'200, .range_g = 2}), Status::InvalidArgument);

    zassert_equal(read_all(sensor), 0U, "acquisition started despite the refusal");
}

/// @relation(SW-RPL-004, scope=function)
ZTEST(replay_sensor, test_other_range_is_refused)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};

    zassert_equal(sensor.start({.frequency_hz = 1'000, .range_g = 8}), Status::InvalidArgument);
}

/// @relation(SW-RPL-004, scope=function)
ZTEST(replay_sensor, test_empty_recording_is_refused)
{
    FakeClock clock;
    ReplaySensor sensor{clock, Recording{.samples = {}, .frequency_hz = 1'000, .range_g = 2},
                        kRestartAtEnd};

    zassert_equal(sensor.start(kConfig), Status::InvalidArgument);

    zassert_equal(clock.advance(10ms), Status::Ok);
    zassert_equal(read_all(sensor), 0U, "acquisition started despite the refusal");
}

/// @relation(SW-RPL-004, scope=function)
ZTEST(replay_sensor, test_stops_responding_fault_with_restart_is_refused)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal,
                        ReplayConfig{.at_end = AtEnd::Restart,
                                     .fault = Fault::StopsResponding,
                                     .respond_samples = 100}};

    zassert_equal(sensor.start(kConfig), Status::InvalidArgument);
}

/// @relation(SW-RPL-002, scope=function)
ZTEST(replay_sensor, test_stop_at_end_delivers_each_sample_once)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(3s), Status::Ok);

    zassert_equal(read_all(sensor), kNormal.samples.size());

    zassert_equal(clock.advance(1s), Status::Ok);
    zassert_equal(read_all(sensor), 0U, "samples after the end of the recording");
}

/// @relation(SW-RPL-002, scope=function)
ZTEST(replay_sensor, test_restart_at_end_loops_with_consecutive_sequence_numbers)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kRestartAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    // One full recording (2000 samples) and 5 more from its start.
    zassert_equal(clock.advance(2'005ms), Status::Ok);

    const std::size_t count = read_all(sensor);

    zassert_equal(count, kNormal.samples.size() + 5U);
    const std::size_t first_of_loop = kNormal.samples.size();
    zassert_equal(buffer[first_of_loop].accel_z_mg, kNormal.samples[0].accel_z_mg,
                  "second loop does not start from the first sample");
    check_consecutive({buffer.data(), count});
}

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_gap_in_the_recording_is_delivered)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kGap, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(1s), Status::Ok);

    const std::size_t count = read_all(sensor);

    // Samples 0 to 499, then the recording resumes at 510: a step of 11.
    zassert_true(count > 501U);
    zassert_equal(buffer[500].seq_num - buffer[499].seq_num, 11U);
    check_consecutive({buffer.data(), 500});
}

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_missing_samples_let_their_periods_pass)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kGap, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);

    // At 505 ms, samples 0 to 499 are due; 500 to 504 are missing from the recording.
    zassert_equal(clock.advance(505ms), Status::Ok);
    zassert_equal(read_all(sensor), 500U);

    // At 515 ms, the recording has resumed: samples 510 to 514.
    zassert_equal(clock.advance(10ms), Status::Ok);
    zassert_equal(read_all(sensor), 5U);
}

/// @relation(SW-RPL-002, scope=function)
ZTEST(replay_sensor, test_restart_keeps_the_recorded_gap_and_continues_across_loops)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kGap, kRestartAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    // One loop lasts 2000 periods (1990 samples and the 10-sample gap); then 600
    // periods of the second loop, with its gap: 590 samples.
    zassert_equal(clock.advance(2'600ms), Status::Ok);

    const std::size_t count = read_all(sensor);
    const std::size_t loop = kGap.samples.size();

    zassert_equal(count, loop + 590U);
    // Across the loop: no gap, the numbering goes on.
    zassert_equal(buffer[loop].seq_num - buffer[loop - 1].seq_num, 1U);
    // In the second loop, the recorded gap is still there.
    zassert_equal(buffer[loop + 500].seq_num - buffer[loop + 499].seq_num, 11U);
}

/// @relation(SW-RPL-002, scope=function)
ZTEST(replay_sensor, test_restart_second_loop_is_paced_like_the_first)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kRestartAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(2'000ms), Status::Ok);
    zassert_equal(read_all(sensor), kNormal.samples.size());

    // The first sample of the second loop is number 2000: due only after 2001 periods.
    zassert_equal(read_all(sensor), 0U, "second loop delivered ahead of its periods");

    zassert_equal(clock.advance(1ms), Status::Ok);
    zassert_equal(read_all(sensor), 1U);
    zassert_equal(buffer[0].seq_num, 2'000U);
}

/// @relation(SW-RPL-001, scope=function)
ZTEST(replay_sensor, test_numbering_starts_at_zero_whatever_the_first_recorded_number)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kOffset, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);

    // The first recorded sample (number 1234) is due after one period, not 1235.
    zassert_equal(clock.advance(1ms), Status::Ok);
    zassert_equal(read_all(sensor), 1U);
    zassert_equal(buffer[0].seq_num, 0U);
    zassert_equal(buffer[0].accel_z_mg, kOffsetSamples[0].accel_z_mg);
}

/// @relation(SW-RPL-002, scope=function)
ZTEST(replay_sensor, test_restart_numbering_is_relative_to_the_first_recorded_number)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kOffset, kRestartAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    // One loop of 5 samples, then 2 more from its start.
    zassert_equal(clock.advance(7ms), Status::Ok);

    const std::size_t count = read_all(sensor);

    zassert_equal(count, 7U);
    zassert_equal(buffer[0].seq_num, 0U);
    zassert_equal(buffer[5].accel_z_mg, kOffsetSamples[0].accel_z_mg,
                  "second loop does not start from the first sample");
    check_consecutive({buffer.data(), count});
}

ZTEST(replay_sensor, test_new_acquisition_starts_from_the_first_sample)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal, kStopAtEnd};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(100ms), Status::Ok);
    zassert_equal(read_all(sensor), 100U);
    zassert_equal(sensor.stop(), Status::Ok);

    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(1ms), Status::Ok);

    zassert_equal(read_all(sensor), 1U);
    zassert_equal(buffer[0].accel_z_mg, kNormal.samples[0].accel_z_mg);
}

/// @relation(SW-RPL-003, scope=function)
ZTEST(replay_sensor, test_absent_sensor_fails_to_start)
{
    FakeClock clock;
    ReplaySensor sensor{
        clock, kNormal,
        ReplayConfig{.at_end = AtEnd::Stop, .fault = Fault::Absent, .respond_samples = 0}};

    zassert_equal(sensor.start(kConfig), Status::IoError);

    zassert_equal(clock.advance(10ms), Status::Ok);
    zassert_equal(read_all(sensor), 0U, "an absent sensor delivered samples");
}

/// @relation(SW-RPL-003, scope=function)
ZTEST(replay_sensor, test_sensor_stops_responding_after_the_configured_samples)
{
    FakeClock clock;
    ReplaySensor sensor{clock, kNormal,
                        ReplayConfig{.at_end = AtEnd::Stop,
                                     .fault = Fault::StopsResponding,
                                     .respond_samples = 100}};
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_equal(clock.advance(1s), Status::Ok);

    zassert_equal(read_all(sensor), 100U, "not exactly the configured samples");

    std::size_t count = 1;
    zassert_equal(sensor.read(buffer, count), Status::IoError);
    zassert_equal(count, 0U);
    zassert_equal(clock.advance(1s), Status::Ok);
    zassert_equal(sensor.read(buffer, count), Status::IoError, "the sensor responds again");
}

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_sample_collector.cpp
 * @brief Unit tests of the sample collector: start and stop of the sensor,
 *        transfer to the ring buffer, sequence check, overflow, read errors,
 *        health counters.
 *
 * The fake sensor returns the samples loaded by the test, sequence numbers
 * included, so each test feeds the exact numbering it needs: a gap, a wrap of
 * the 32-bit counter, a step back. The ring buffer has the capacity of the
 * firmware (4096 entries); it is a file-scope object, emptied before each test.
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/module_log.hpp"
#include "core/sample_collector.hpp"
#include "fakes/fake_log.hpp"
#include "fakes/fake_sensor.hpp"
#include "ports/log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using ef::Sample;
using ef::SensorConfig;
using ef::Severity;
using ef::Status;
using ef::core::kRingCapacity;
using ef::core::LogModule;
using ef::core::ModuleLog;
using ef::core::SampleCollector;
using ef::core::SampleRing;
using ef::core::SensorFault;
using ef::test::FakeLog;
using ef::test::FakeSensor;

namespace
{

constexpr SensorConfig kConfig{.frequency_hz = 1'000, .range_g = 2};

// Holds references and the state of the sequence check: not copyable.
static_assert(!std::is_copy_constructible_v<SampleCollector>);
static_assert(!std::is_copy_assignable_v<SampleCollector>);

/// Samples collected in one collect() call at most.
constexpr std::size_t kPerCollect =
    SampleCollector::kReadBatch * SampleCollector::kMaxReadsPerCollect;

/// Ring buffer of the firmware size; too large for a test stack.
SampleRing ring;

/// Samples loaded into the fake sensor; too large for a test stack.
std::array<Sample, kRingCapacity + 1'000> samples;

/// Fills samples[0..count) with consecutive numbers from @p first; returns that part.
std::span<const Sample> consecutive(std::uint32_t first, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        samples[i] = Sample{.seq_num = first + static_cast<std::uint32_t>(i),
                            .accel_x_mg = static_cast<std::int16_t>(i),
                            .accel_y_mg = 0,
                            .accel_z_mg = 1'000};
    }
    return {samples.data(), count};
}

/// Fills samples[0..numbers.size()) with the given sequence numbers; returns that part.
std::span<const Sample> numbered(std::initializer_list<std::uint32_t> numbers)
{
    std::size_t i = 0;
    for (const std::uint32_t number : numbers)
    {
        samples[i] = Sample{.seq_num = number, .accel_x_mg = 0, .accel_y_mg = 0, .accel_z_mg = 0};
        ++i;
    }
    return {samples.data(), i};
}

/// Calls collect() until the sensor has nothing left; false if a call failed.
bool collect_all(SampleCollector& collector, const FakeSensor& sensor)
{
    bool ok = true;
    for (std::size_t call = 0; (call < 100U) && (sensor.remaining() > 0U); ++call)
    {
        ok = (collector.collect() == Status::Ok) && ok;
    }
    return ok;
}

void empty_ring(void* /*fixture*/)
{
    ring.discard_all();
}

} // namespace

ZTEST_SUITE(sample_collector, nullptr, nullptr, empty_ring, nullptr, nullptr);

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_start_starts_the_sensor_with_the_configuration)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};

    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_true(sensor.started());
    zassert_equal(sensor.config().frequency_hz, kConfig.frequency_hz);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_second_start_is_refused)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.start(kConfig), Status::InvalidArgument);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_sensor_start_failure_is_returned_and_nothing_is_collected)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, 10));
    sensor.fail_next_start(Status::IoError);

    zassert_equal(collector.start(kConfig), Status::IoError);

    zassert_equal(collector.collect(), Status::Ok);
    zassert_equal(sensor.read_calls(), 0U, "the sensor was read while not started");
    zassert_equal(ring.size(), 0U);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_collect_before_start_reads_nothing)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(sensor.read_calls(), 0U);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_samples_reach_the_ring_buffer_in_order_with_their_values)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(100, 10));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(ring.size(), 10U);
    for (std::size_t i = 0; i < 10U; ++i)
    {
        zassert_equal(ring.peek(i).seq_num, 100U + i, "entry %zu", i);
        zassert_equal(ring.peek(i).accel_x_mg, static_cast<std::int16_t>(i));
        zassert_equal(ring.peek(i).accel_z_mg, 1'000);
    }
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_only_the_first_sample_after_start_opens_a_segment)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, 5));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_true(ring.peek(0).segment_start);
    for (std::size_t i = 1; i < 5U; ++i)
    {
        zassert_false(ring.peek(i).segment_start, "entry %zu", i);
    }
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_one_collect_reads_a_bounded_number_of_samples)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, kPerCollect + 100U));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(ring.size(), kPerCollect);
    zassert_equal(sensor.read_calls(), SampleCollector::kMaxReadsPerCollect);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_collect_stops_reading_once_the_sensor_is_drained)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, SampleCollector::kReadBatch + 1U));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    // One full batch, then one short read that empties the sensor.
    zassert_equal(sensor.read_calls(), 2U);
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_first_sample_is_the_reference_whatever_its_number)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(1'234, 10));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 0U);
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_gap_adds_its_size_to_the_lost_samples)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(numbered({497, 498, 499, 510, 511}));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 10U);
    zassert_equal(ring.size(), 5U, "a sample after the gap was not stored");
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_wrap_of_the_sequence_number_is_not_a_loss)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(numbered({0xFFFF'FFFEU, 0xFFFF'FFFFU, 0U, 1U}));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 0U);
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_gap_across_the_wrap_is_counted_exactly)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    // 0xFFFFFFFF, 0, 1 and 2 are missing.
    sensor.load(numbered({0xFFFF'FFFEU, 3U}));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 4U);
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_step_back_is_not_counted_as_billions_of_losses)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    // 99 goes back: the port contract is broken, not a gap.
    sensor.load(numbered({100, 101, 99, 100, 101}));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 0U);
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(sample_collector, test_full_ring_drops_and_counts_without_counting_a_gap)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, kRingCapacity + 500U));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_true(collect_all(collector, sensor), "collect() failed or blocked");

    zassert_equal(ring.size(), kRingCapacity);
    zassert_equal(collector.counters().overflow_drops, 500U);
    zassert_equal(collector.counters().sequence_gaps, 0U, "dropped samples counted twice");
    zassert_equal(sensor.remaining(), 0U, "the sensor was not drained while the ring was full");
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(sample_collector, test_overflow_is_logged_once_at_start_and_once_at_end)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, kRingCapacity + 500U));
    zassert_equal(collector.start(kConfig), Status::Ok);
    zassert_true(collect_all(collector, sensor));

    zassert_equal(log.count(Severity::Warning), 1U, "one warning per dropped sample");
    zassert_true(log.last_module() == "acquisition");

    // The consumer frees space: the next sample is accepted again.
    ring.discard_all();
    sensor.load(numbered({kRingCapacity + 500U}));
    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(log.count(Severity::Info), 1U, "end of the overflow not logged");
    zassert_equal(ring.size(), 1U);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_read_error_is_returned_counted_and_raises_the_fault)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, 10));
    zassert_equal(collector.start(kConfig), Status::Ok);
    sensor.fail_on_read(1, Status::IoError);

    zassert_equal(collector.collect(), Status::IoError);

    zassert_equal(collector.counters().read_errors, 1U);
    zassert_equal(collector.fault(), SensorFault::IoError);
    zassert_equal(log.count(Severity::Error), 1U);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_fault_clears_when_samples_come_back)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, 10));
    zassert_equal(collector.start(kConfig), Status::Ok);
    sensor.fail_on_read(1, Status::IoError);
    zassert_equal(collector.collect(), Status::IoError);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.fault(), SensorFault::None);
    zassert_equal(ring.size(), 10U);
    zassert_equal(collector.counters().read_errors, 1U, "the error count must not decrease");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_repeated_read_errors_are_counted_but_logged_once)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    zassert_equal(collector.start(kConfig), Status::Ok);
    sensor.fail_on_read(1, Status::IoError);
    zassert_equal(collector.collect(), Status::IoError);
    sensor.fail_on_read(2, Status::IoError);

    zassert_equal(collector.collect(), Status::IoError);

    zassert_equal(collector.counters().read_errors, 2U);
    zassert_equal(log.count(Severity::Error), 1U, "one error log per failed read");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_stop_stops_the_sensor_and_can_be_repeated)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.stop(), Status::Ok);
    zassert_equal(collector.stop(), Status::Ok);

    zassert_false(sensor.started());
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(sample_collector, test_restart_takes_a_new_reference_and_keeps_the_counters)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(numbered({0, 1, 5}));
    zassert_equal(collector.start(kConfig), Status::Ok);
    zassert_equal(collector.collect(), Status::Ok);
    zassert_equal(collector.stop(), Status::Ok);

    // The sensor numbering restarts elsewhere: no loss across a restart.
    sensor.load(numbered({1'000, 1'001}));
    zassert_equal(collector.start(kConfig), Status::Ok);
    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().sequence_gaps, 3U,
                  "counters reset, or a loss across the restart");
    zassert_true(ring.peek(3).segment_start, "no new segment after the restart");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(sample_collector, test_received_samples_are_counted_dropped_ones_included)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, kRingCapacity + 500U));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_true(collect_all(collector, sensor), "collect() failed or blocked");

    zassert_equal(collector.counters().samples_received, kRingCapacity + 500U);
}

/// @relation(SW-HLTH-001, scope=function)
ZTEST(sample_collector, test_acquired_samples_count_like_the_received_ones)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    sensor.load(consecutive(0, kRingCapacity + 500U));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_true(collect_all(collector, sensor), "collect() failed or blocked");

    zassert_equal(collector.counters().samples_acquired, kRingCapacity + 500U);
}

/// @relation(SW-HLTH-001, scope=function)
ZTEST(sample_collector, test_each_gap_counts_one_event_whatever_its_size)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    // 3 and 4 are missing, then 7, 8 and 9: two gaps, five lost samples.
    sensor.load(numbered({1, 2, 5, 6, 10}));
    zassert_equal(collector.start(kConfig), Status::Ok);

    zassert_equal(collector.collect(), Status::Ok);

    zassert_equal(collector.counters().gap_events, 2U);
    zassert_equal(collector.counters().sequence_gaps, 5U);
}

/// @relation(SW-HLTH-001, scope=function)
ZTEST(sample_collector, test_each_overflow_episode_counts_once)
{
    FakeSensor sensor;
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};
    SampleCollector collector{sensor, ring, module_log};
    zassert_equal(collector.start(kConfig), Status::Ok);

    // First episode: 500 samples dropped.
    sensor.load(consecutive(0, kRingCapacity + 500U));
    zassert_true(collect_all(collector, sensor));
    zassert_equal(collector.counters().overflow_episodes, 1U, "one per dropped sample?");

    // The consumer frees the ring: the next sample ends the episode.
    ring.discard_all();
    sensor.load(consecutive(kRingCapacity + 500U, 1U));
    zassert_equal(collector.collect(), Status::Ok);
    zassert_equal(collector.counters().overflow_episodes, 1U);

    // Second episode.
    sensor.load(consecutive(kRingCapacity + 501U, kRingCapacity + 10U));
    zassert_true(collect_all(collector, sensor));
    zassert_equal(collector.counters().overflow_episodes, 2U);
    zassert_equal(collector.counters().gap_events, 0U, "dropped samples counted as gaps");
}

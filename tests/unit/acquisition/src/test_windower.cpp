/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_windower.cpp
 * @brief Unit tests of the windower: configuration check, window contents,
 *        overlap, wrap of the ring buffer, lost samples and timestamps.
 *
 * Each test fills the ring buffer itself, through its writer, as the sample
 * collector would: the windower is tested without any sensor.
 */

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/buffered_sample.hpp"
#include "core/windower.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using namespace std::chrono_literals;
using ef::Sample;
using ef::Status;
using ef::core::BufferedSample;
using ef::core::kMaxWindowLength;
using ef::core::kRingCapacity;
using ef::core::SampleRing;
using ef::core::WindowConfig;
using ef::core::Windower;
using ef::core::WindowInfo;

namespace
{

constexpr std::uint32_t kFrequencyHz = 1'000;

// Owns no data but a reference to the ring buffer and its reading state: not copyable.
static_assert(!std::is_copy_constructible_v<Windower>);
static_assert(!std::is_copy_assignable_v<Windower>);

/// Ring buffer of the firmware size; too large for a test stack.
SampleRing ring;

/// Window buffer of the largest window.
std::array<Sample, kMaxWindowLength> window;

/// Pushes @p count consecutive samples numbered from @p first; the first one opens a segment
/// if @p segment_start. Returns true if all were accepted.
bool push_consecutive(std::uint32_t first, std::size_t count, bool segment_start = false)
{
    bool all_accepted = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        const BufferedSample entry{.seq_num = first + static_cast<std::uint32_t>(i),
                                   .accel_x_mg = static_cast<std::int16_t>(i),
                                   .accel_y_mg = 0,
                                   .accel_z_mg = 1'000,
                                   .segment_start = segment_start && (i == 0U)};
        all_accepted = ring.push(entry) && all_accepted;
    }
    return all_accepted;
}

/// Calls next_window() with the first @p length entries of the window buffer.
Status next(Windower& windower, std::size_t length, WindowInfo& info, bool& ready)
{
    return windower.next_window(std::span<Sample>{window.data(), length}, info, ready);
}

void empty_ring(void* /*fixture*/)
{
    ring.discard_all();
}

} // namespace

ZTEST_SUITE(windower, nullptr, nullptr, empty_ring, nullptr, nullptr);

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_invalid_configurations_are_refused)
{
    Windower windower{ring};

    zassert_equal(windower.start({.length = 0, .hop = 1}, kFrequencyHz, 0us),
                  Status::InvalidArgument);
    zassert_equal(windower.start({.length = kMaxWindowLength + 1U, .hop = 1}, kFrequencyHz, 0us),
                  Status::InvalidArgument);
    zassert_equal(windower.start({.length = 8, .hop = 0}, kFrequencyHz, 0us),
                  Status::InvalidArgument);
    zassert_equal(windower.start({.length = 8, .hop = 9}, kFrequencyHz, 0us),
                  Status::InvalidArgument, "a hop larger than the window is for a later milestone");
    zassert_equal(windower.start({.length = 8, .hop = 4}, 0, 0us), Status::InvalidArgument);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_limits_of_the_configuration_are_accepted)
{
    Windower windower{ring};

    zassert_equal(windower.start({.length = 1, .hop = 1}, kFrequencyHz, 0us), Status::Ok);
    zassert_equal(
        windower.start({.length = kMaxWindowLength, .hop = kMaxWindowLength}, kFrequencyHz, 0us),
        Status::Ok);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_no_window_before_start)
{
    Windower windower{ring};
    zassert_true(push_consecutive(0, 16, true));
    WindowInfo info{};
    bool ready = true;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_false(ready);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_start_discards_the_samples_already_buffered)
{
    Windower windower{ring};
    zassert_true(push_consecutive(0, 8, true));

    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);

    zassert_equal(ring.size(), 0U);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_window_is_not_ready_until_complete)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, 7, true));
    WindowInfo info{};
    bool ready = true;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_false(ready);
    zassert_equal(ring.size(), 7U, "samples consumed by an incomplete window");
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_window_holds_consecutive_samples_with_their_values)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(100, 8, true));
    WindowInfo info{};
    bool ready = false;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_true(ready);
    for (std::size_t i = 0; i < 8U; ++i)
    {
        zassert_equal(window[i].seq_num, 100U + i, "sample %zu", i);
        zassert_equal(window[i].accel_x_mg, static_cast<std::int16_t>(i));
        zassert_equal(window[i].accel_z_mg, 1'000);
    }
    zassert_equal(info.first_seq, 100U);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_overlapping_windows_advance_by_the_hop)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 4}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, 16, true));
    WindowInfo info{};
    bool ready = false;

    // Windows start at 0, 4 and 8; the one at 12 needs samples 12 to 19.
    for (const std::uint32_t first : {0U, 4U, 8U})
    {
        zassert_equal(next(windower, 8, info, ready), Status::Ok);
        zassert_true(ready, "window at %u", first);
        zassert_equal(window[0].seq_num, first);
        zassert_equal(window[7].seq_num, first + 7U);
    }
    zassert_equal(next(windower, 8, info, ready), Status::Ok);
    zassert_false(ready);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_window_across_the_end_of_the_ring_storage_is_contiguous)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 1'000, .hop = 1'000}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, kRingCapacity, true));
    WindowInfo info{};
    bool ready = false;
    for (std::size_t w = 0; w < 4U; ++w)
    {
        zassert_equal(next(windower, 1'000, info, ready), Status::Ok);
        zassert_true(ready);
    }

    // Samples 4000 to 4999 sit at the end of the storage and wrap to its start.
    zassert_true(push_consecutive(kRingCapacity, 1'000));
    zassert_equal(next(windower, 1'000, info, ready), Status::Ok);

    zassert_true(ready);
    for (std::size_t i = 0; i < 1'000U; ++i)
    {
        zassert_equal(window[i].seq_num, 4'000U + i, "sample %zu", i);
    }
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_complete_window_has_no_lost_samples)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, 8, true));
    WindowInfo info{};
    bool ready = false;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_equal(info.lost_samples, 0U);
    zassert_false(info.degraded());
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(windower, test_window_with_a_gap_reports_its_lost_samples)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    // 4 and 5 are missing.
    zassert_true(push_consecutive(0, 4, true));
    zassert_true(push_consecutive(6, 4));
    WindowInfo info{};
    bool ready = false;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_true(ready, "a window with a gap must still be delivered");
    zassert_equal(info.lost_samples, 2U);
    zassert_true(info.degraded());
}

/// @relation(SW-ACQ-002, scope=function)
ZTEST(windower, test_window_across_the_wrap_of_the_sequence_number_loses_nothing)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0xFFFF'FFFCU, 8, true));
    WindowInfo info{};
    bool ready = false;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_equal(info.lost_samples, 0U);
}

/// @relation(SW-ACQ-007, scope=function)
ZTEST(windower, test_window_end_time_follows_the_numbering)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 1s), Status::Ok);
    zassert_true(push_consecutive(100, 16, true));
    WindowInfo info{};
    bool ready = false;

    // At 1 kHz, the first window ends 8 periods after the start, the second 16.
    zassert_equal(next(windower, 8, info, ready), Status::Ok);
    zassert_equal(info.end_us, 1'008'000U);
    zassert_equal(next(windower, 8, info, ready), Status::Ok);
    zassert_equal(info.end_us, 1'016'000U);
}

/// @relation(SW-ACQ-007, scope=function)
ZTEST(windower, test_window_end_time_includes_the_periods_of_lost_samples)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 1s), Status::Ok);
    // 104 to 109 are missing: the window ends with 113, 14 periods after the start.
    zassert_true(push_consecutive(100, 4, true));
    zassert_true(push_consecutive(110, 4));
    WindowInfo info{};
    bool ready = false;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_equal(info.end_us, 1'014'000U);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_window_buffer_smaller_than_the_window_is_refused)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, 8, true));
    WindowInfo info{};
    bool ready = true;

    zassert_equal(next(windower, 7, info, ready), Status::InvalidArgument);

    zassert_false(ready);
    zassert_equal(ring.size(), 8U, "samples consumed by a refused call");
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_no_window_after_stop)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(push_consecutive(0, 8, true));
    windower.stop();
    WindowInfo info{};
    bool ready = true;

    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_false(ready);
}

/// @relation(SW-ACQ-004, scope=function)
ZTEST(windower, test_running_follows_start_and_stop)
{
    Windower windower{ring};
    zassert_false(windower.running());

    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 0us), Status::Ok);
    zassert_true(windower.running());

    windower.stop();
    zassert_false(windower.running());
}

/// @relation(SW-ACQ-007, scope=function)
ZTEST(windower, test_restart_takes_a_new_time_reference)
{
    Windower windower{ring};
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 1s), Status::Ok);
    zassert_true(push_consecutive(10'000, 8, true));
    WindowInfo info{};
    bool ready = false;
    zassert_equal(next(windower, 8, info, ready), Status::Ok);
    zassert_true(ready);
    windower.stop();

    // New run: new origin, numbering starting again from 0.
    zassert_equal(windower.start({.length = 8, .hop = 8}, kFrequencyHz, 2s), Status::Ok);
    zassert_true(push_consecutive(0, 8, true));
    zassert_equal(next(windower, 8, info, ready), Status::Ok);

    zassert_true(ready);
    zassert_equal(info.first_seq, 0U);
    zassert_equal(info.end_us, 2'000'000U + (8U * 1'000U),
                  "the reference of the previous run was kept");
}

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_ring_buffer.cpp
 * @brief Unit tests of the core ring buffer: order, full, wrap-around,
 *        discard and high watermark.
 *
 * A small buffer of 8 integers makes every edge case reachable in a few
 * pushes. Producer and consumer calls are made from one thread here; the
 * single-producer single-consumer contract between threads is a matter of
 * design (see the acquisition design note), not of these tests.
 */

#include <cstddef>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/ring_buffer.hpp"

using ef::core::RingBuffer;

namespace
{

constexpr std::size_t kCapacity = 8;
using SmallRing = RingBuffer<int, kCapacity>;

// One buffer, one owner: a copy would split the data between two indices.
static_assert(!std::is_copy_constructible_v<SmallRing>);
static_assert(!std::is_copy_assignable_v<SmallRing>);

/// Pushes @p count values from @p first, increasing by one; true if all were accepted.
bool push_values(SmallRing& ring, int first, std::size_t count)
{
    bool all_accepted = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        all_accepted = ring.push(first + static_cast<int>(i)) && all_accepted;
    }
    return all_accepted;
}

} // namespace

ZTEST_SUITE(ring_buffer, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_starts_empty)
{
    SmallRing ring;

    zassert_equal(ring.size(), 0U);
    zassert_equal(ring.high_watermark(), 0U);
    zassert_equal(SmallRing::capacity(), kCapacity);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_items_come_out_in_the_order_they_were_pushed)
{
    SmallRing ring;
    zassert_true(push_values(ring, 10, 3));

    zassert_equal(ring.size(), 3U);
    zassert_equal(ring.peek(0), 10);
    zassert_equal(ring.peek(1), 11);
    zassert_equal(ring.peek(2), 12);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_peek_does_not_remove)
{
    SmallRing ring;
    zassert_true(push_values(ring, 10, 2));

    zassert_equal(ring.peek(0), 10);
    zassert_equal(ring.peek(0), 10);
    zassert_equal(ring.size(), 2U);
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_full_buffer_refuses_new_items_and_keeps_old_ones)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));

    zassert_false(ring.push(99), "pushed into a full buffer");
    zassert_equal(ring.size(), kCapacity);
    zassert_equal(ring.peek(0), 0, "an old item was overwritten");
    zassert_equal(ring.peek(kCapacity - 1), static_cast<int>(kCapacity) - 1);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_frees_space_from_the_oldest)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));

    ring.discard(3);

    zassert_equal(ring.size(), kCapacity - 3);
    zassert_equal(ring.peek(0), 3);
    zassert_true(push_values(ring, 100, 3), "freed space not reusable");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_beyond_the_size_only_empties)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 3));

    ring.discard(5);

    zassert_equal(ring.size(), 0U);
    zassert_true(push_values(ring, 0, kCapacity), "capacity lost after over-discard");
    zassert_false(ring.push(99));
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_items_keep_their_order_across_the_end_of_the_storage)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 6));
    ring.discard(6);

    // Positions 6 and 7 of the storage, then 0 to 3.
    zassert_true(push_values(ring, 20, 6));

    for (std::size_t i = 0; i < 6; ++i)
    {
        zassert_equal(ring.peek(i), 20 + static_cast<int>(i), "item %zu", i);
    }
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_all_empties_and_frees_everything)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 5));

    ring.discard_all();

    zassert_equal(ring.size(), 0U);
    zassert_true(push_values(ring, 0, kCapacity));
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_high_watermark_keeps_the_highest_fill_level)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 5));
    ring.discard(4);
    zassert_true(push_values(ring, 0, 2));

    zassert_equal(ring.size(), 3U);
    zassert_equal(ring.high_watermark(), 5U, "the highest level was forgotten");
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_high_watermark_reaches_the_capacity_when_full)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));
    zassert_false(ring.push(0));

    zassert_equal(ring.high_watermark(), kCapacity);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_size_stays_right_after_many_turns_of_the_storage)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 2));

    // Push 4, discard 4, twenty times: both indices go far beyond the capacity.
    for (std::size_t turn = 0; turn < 20U; ++turn)
    {
        zassert_true(push_values(ring, 0, 4), "turn %zu", turn);
        ring.discard(4);

        zassert_equal(ring.size(), 2U, "turn %zu: size %zu", turn, ring.size());
    }
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_items_keep_their_order_after_many_turns_of_the_storage)
{
    SmallRing ring;

    // 5 turns of the storage: indices from 40 upwards.
    for (int value = 0; value < 40; ++value)
    {
        zassert_true(ring.push(value));
        ring.discard(1);
    }
    zassert_true(push_values(ring, 100, kCapacity));

    zassert_equal(ring.size(), kCapacity);
    for (std::size_t i = 0; i < kCapacity; ++i)
    {
        zassert_equal(ring.peek(i), 100 + static_cast<int>(i), "item %zu", i);
    }
    ring.discard(3);
    zassert_equal(ring.size(), kCapacity - 3U);
    zassert_equal(ring.peek(0), 103);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_all_after_many_turns_of_the_storage_empties)
{
    SmallRing ring;
    for (int value = 0; value < 37; ++value)
    {
        zassert_true(ring.push(value));
        ring.discard(1);
    }
    zassert_true(push_values(ring, 0, 5));

    ring.discard_all();

    zassert_equal(ring.size(), 0U);
    zassert_true(push_values(ring, 0, kCapacity), "capacity lost");
    zassert_false(ring.push(99));
}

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
 * pushes. The writer and the reader are used from one thread here; the
 * single-producer single-consumer contract between threads is a matter of
 * design (see the acquisition design note), not of these tests.
 */

#include <cstddef>

#include <zephyr/ztest.h>

#include "core/ring_buffer.hpp"

using ef::core::RingBuffer;

namespace
{

constexpr std::size_t kCapacity = 8;
using SmallRing = RingBuffer<int, kCapacity>;

/// Pushes @p count values from @p first, increasing by one; true if all were accepted.
bool push_values(SmallRing& ring, int first, std::size_t count)
{
    bool all_accepted = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        all_accepted = ring.writer().push(first + static_cast<int>(i)) && all_accepted;
    }
    return all_accepted;
}

} // namespace

ZTEST_SUITE(ring_buffer, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_starts_empty)
{
    SmallRing ring;

    zassert_equal(ring.reader().size(), 0U);
    zassert_equal(ring.high_watermark(), 0U);
    zassert_equal(SmallRing::capacity(), kCapacity);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_items_come_out_in_the_order_they_were_pushed)
{
    SmallRing ring;
    zassert_true(push_values(ring, 10, 3));

    zassert_equal(ring.reader().size(), 3U);
    zassert_equal(ring.reader().peek(0), 10);
    zassert_equal(ring.reader().peek(1), 11);
    zassert_equal(ring.reader().peek(2), 12);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_peek_does_not_remove)
{
    SmallRing ring;
    zassert_true(push_values(ring, 10, 2));

    zassert_equal(ring.reader().peek(0), 10);
    zassert_equal(ring.reader().peek(0), 10);
    zassert_equal(ring.reader().size(), 2U);
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_full_buffer_refuses_new_items_and_keeps_old_ones)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));

    zassert_false(ring.writer().push(99), "pushed into a full buffer");
    zassert_equal(ring.reader().size(), kCapacity);
    zassert_equal(ring.reader().peek(0), 0, "an old item was overwritten");
    zassert_equal(ring.reader().peek(kCapacity - 1), static_cast<int>(kCapacity) - 1);
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_frees_space_from_the_oldest)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));

    ring.reader().discard(3);

    zassert_equal(ring.reader().size(), kCapacity - 3);
    zassert_equal(ring.reader().peek(0), 3);
    zassert_true(push_values(ring, 100, 3), "freed space not reusable");
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_beyond_the_size_only_empties)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 3));

    ring.reader().discard(5);

    zassert_equal(ring.reader().size(), 0U);
    zassert_true(push_values(ring, 0, kCapacity), "capacity lost after over-discard");
    zassert_false(ring.writer().push(99));
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_items_keep_their_order_across_the_end_of_the_storage)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 6));
    ring.reader().discard(6);

    // Positions 6 and 7 of the storage, then 0 to 3.
    zassert_true(push_values(ring, 20, 6));

    for (std::size_t i = 0; i < 6; ++i)
    {
        zassert_equal(ring.reader().peek(i), 20 + static_cast<int>(i), "item %zu", i);
    }
}

/// @relation(SW-ACQ-001, scope=function)
ZTEST(ring_buffer, test_discard_all_empties_and_frees_everything)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 5));

    ring.reader().discard_all();

    zassert_equal(ring.reader().size(), 0U);
    zassert_true(push_values(ring, 0, kCapacity));
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_high_watermark_keeps_the_highest_fill_level)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, 5));
    ring.reader().discard(4);
    zassert_true(push_values(ring, 0, 2));

    zassert_equal(ring.reader().size(), 3U);
    zassert_equal(ring.high_watermark(), 5U, "the highest level was forgotten");
}

/// @relation(SW-ACQ-003, scope=function)
ZTEST(ring_buffer, test_high_watermark_reaches_the_capacity_when_full)
{
    SmallRing ring;
    zassert_true(push_values(ring, 0, kCapacity));
    zassert_false(ring.writer().push(0));

    zassert_equal(ring.high_watermark(), kCapacity);
}

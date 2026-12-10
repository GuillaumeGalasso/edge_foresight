/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_drop_oldest_queue.cpp
 * @brief Unit tests of the drop-oldest queue: order, full, wrap-around.
 */

#include <cstddef>

#include <zephyr/ztest.h>

#include "adapters/zephyr/drop_oldest_queue.hpp"

using ef::adapter::zephyr::DropOldestQueue;

namespace
{
constexpr std::size_t kCapacity = 4;
using SmallQueue = DropOldestQueue<int, kCapacity>;
} // namespace

ZTEST_SUITE(drop_oldest_queue, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_new_queue_is_empty)
{
    SmallQueue queue;
    int item = 42;

    zassert_equal(queue.size(), 0U);
    zassert_false(queue.pop(item));
    zassert_equal(item, 42, "item written by a pop on an empty queue");
    zassert_equal(SmallQueue::capacity(), kCapacity);
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_items_come_out_in_order)
{
    SmallQueue queue;
    for (int value = 1; value <= 3; ++value)
    {
        zassert_false(queue.push(value), "dropped while not full");
    }
    zassert_equal(queue.size(), 3U);

    for (int value = 1; value <= 3; ++value)
    {
        int item = 0;
        zassert_true(queue.pop(item));
        zassert_equal(item, value);
    }
    zassert_equal(queue.size(), 0U);
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_push_on_a_full_queue_drops_the_oldest)
{
    SmallQueue queue;
    for (int value = 1; value <= 4; ++value)
    {
        zassert_false(queue.push(value));
    }

    zassert_true(queue.push(5), "no drop reported");

    zassert_equal(queue.size(), kCapacity);
    for (int value = 2; value <= 5; ++value)
    {
        int item = 0;
        zassert_true(queue.pop(item));
        zassert_equal(item, value, "the newest items were not kept");
    }
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_many_drops_keep_the_last_items)
{
    SmallQueue queue;
    std::size_t drops = 0;
    for (int value = 1; value <= 10; ++value)
    {
        drops += queue.push(value) ? 1U : 0U;
    }

    zassert_equal(drops, 6U);
    for (int value = 7; value <= 10; ++value)
    {
        int item = 0;
        zassert_true(queue.pop(item));
        zassert_equal(item, value);
    }
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_order_survives_many_turns_of_the_storage)
{
    SmallQueue queue;
    int next_in = 0;
    int next_out = 0;

    // Push 3, pop 2, many times: the start of the queue moves around the storage.
    for (int turn = 0; turn < 10; ++turn)
    {
        for (int i = 0; i < 3; ++i)
        {
            (void)queue.push(next_in++);
        }
        for (int i = 0; i < 2; ++i)
        {
            int item = -1;
            zassert_true(queue.pop(item));
            // Items dropped by a full queue are skipped: what comes out only increases.
            zassert_true(item >= next_out, "turn %d: %d after %d", turn, item, next_out);
            next_out = item + 1;
        }
        zassert_true(queue.size() <= kCapacity);
    }
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(drop_oldest_queue, test_queue_of_one_keeps_the_last_item)
{
    DropOldestQueue<int, 1> queue;

    zassert_false(queue.push(1));
    zassert_true(queue.push(2));
    zassert_true(queue.push(3));

    int item = 0;
    zassert_true(queue.pop(item));
    zassert_equal(item, 3);
    zassert_false(queue.pop(item));
}

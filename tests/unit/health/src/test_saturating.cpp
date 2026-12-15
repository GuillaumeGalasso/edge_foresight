/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_saturating.cpp
 * @brief Unit tests of the saturating arithmetic of the counters.
 */

#include <atomic>
#include <cstdint>

#include <zephyr/ztest.h>

#include "core/saturating.hpp"

using ef::core::kCounterMax;
using ef::core::saturating_add;
using ef::core::saturating_increment;

ZTEST_SUITE(saturating, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-HLTH-002, scope=function)
ZTEST(saturating, test_add_below_the_maximum_is_the_plain_sum)
{
    // Usable at compile time: the sum below is computed by the compiler.
    constexpr std::uint32_t kAtCompileTime = saturating_add(2U, 3U);
    zassert_equal(kAtCompileTime, 5U);
    zassert_equal(saturating_add(0U, 0U), 0U);
    zassert_equal(saturating_add(1'000U, 234U), 1'234U);
    zassert_equal(saturating_add(kCounterMax - 10U, 10U), kCounterMax, "exact fit");
}

/// @relation(SW-HLTH-002, scope=function)
ZTEST(saturating, test_add_beyond_the_maximum_stops_at_the_maximum)
{
    zassert_equal(saturating_add(kCounterMax, 1U), kCounterMax, "wrapped to 0");
    zassert_equal(saturating_add(kCounterMax - 5U, 10U), kCounterMax);
    zassert_equal(saturating_add(10U, kCounterMax - 5U), kCounterMax, "not symmetric");
    zassert_equal(saturating_add(kCounterMax, kCounterMax), kCounterMax);
}

/// @relation(SW-HLTH-002, scope=function)
ZTEST(saturating, test_increment_adds_one_by_default_and_any_amount)
{
    std::atomic<std::uint32_t> counter{0U};

    saturating_increment(counter);
    zassert_equal(counter.load(), 1U);

    saturating_increment(counter, 41U);
    zassert_equal(counter.load(), 42U);
}

/// @relation(SW-HLTH-002, scope=function)
ZTEST(saturating, test_increment_stops_at_the_maximum)
{
    std::atomic<std::uint32_t> counter{kCounterMax - 1U};

    saturating_increment(counter, 5U);
    zassert_equal(counter.load(), kCounterMax);

    saturating_increment(counter);
    zassert_equal(counter.load(), kCounterMax, "wrapped after the maximum");
}

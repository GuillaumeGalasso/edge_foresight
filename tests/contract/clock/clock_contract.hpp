/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock_contract.hpp
 * @brief Contract test suite of the clock port, run on every implementation.
 *
 * Each check takes the clock only through the port interface. The test
 * application of an implementation calls each check from its own test case.
 * Checks that need time to pass take a callable from the implementation's test:
 * it advances a fake clock, or waits for a real one.
 */

#ifndef CONTRACT_CLOCK_CLOCK_CONTRACT_HPP
#define CONTRACT_CLOCK_CLOCK_CONTRACT_HPP

#include <chrono>
#include <cstddef>

#include <zephyr/ztest.h>

#include "ports/clock.hpp"

namespace ef::test::clock_contract
{

/// Number of successive reads compared by check_never_decreases().
inline constexpr std::size_t kReads = 1'000;

/**
 * @brief The time is never negative and never decreases from one read to the next.
 * @relation(SW-CLK-001, scope=function)
 */
inline void check_never_decreases(const Clock& clock)
{
    std::chrono::microseconds previous = clock.now_us();
    zassert_true(previous >= std::chrono::microseconds::zero(), "negative time");

    for (std::size_t i = 0; i < kReads; ++i)
    {
        const std::chrono::microseconds current = clock.now_us();
        zassert_true(current >= previous, "read %zu: time went back", i);
        previous = current;
    }
}

/**
 * @brief After @p elapsed has passed, the time has moved forward by at least
 *        @p elapsed minus @p resolution, the step of the implementation.
 *
 * @param[in] clock      Clock under test.
 * @param[in] pass_time  Makes @p elapsed pass for this clock (advances or waits).
 * @param[in] elapsed    Duration made to pass.
 * @param[in] resolution Smallest step of the clock; zero for an exact clock.
 *
 * @relation(SW-CLK-001, scope=function)
 */
template <typename PassTime>
void check_follows_elapsed_time(const Clock& clock, PassTime pass_time,
                                std::chrono::microseconds elapsed,
                                std::chrono::microseconds resolution)
{
    const std::chrono::microseconds before = clock.now_us();
    pass_time(elapsed);
    const std::chrono::microseconds after = clock.now_us();

    zassert_true(after - before >= elapsed - resolution, "moved %lld us for %lld us elapsed",
                 static_cast<long long>((after - before).count()),
                 static_cast<long long>(elapsed.count()));
}

} // namespace ef::test::clock_contract

#endif // CONTRACT_CLOCK_CLOCK_CONTRACT_HPP

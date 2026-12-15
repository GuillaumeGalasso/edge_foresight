/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Saturating arithmetic on the 32-bit counters of the core.
 *
 * A counter only increases and stops at its maximum value instead of wrapping:
 * a saturated counter stays meaningful ("at least that many"), a wrapped one
 * would look small again.
 *
 * @relation(SW-HLTH-002, scope=file)
 */

#ifndef CORE_SATURATING_HPP
#define CORE_SATURATING_HPP

#include <atomic>
#include <cstdint>
#include <limits>

namespace ef::core
{

/// Largest value of a counter.
inline constexpr std::uint32_t kCounterMax = std::numeric_limits<std::uint32_t>::max();

// TODO: ton code (ticket 13, step 1). These bodies only make the tests build.

/**
 * @brief Sum of two counters, saturated.
 * @return @p a + @p b, or kCounterMax when the sum does not fit.
 */
[[nodiscard]] constexpr std::uint32_t saturating_add(std::uint32_t a, std::uint32_t b)
{
    std::uint32_t res = kCounterMax;
    if (a <= (kCounterMax - b))
    {
        res = a + b;
    }

    return res;
}

/**
 * @brief Adds @p amount to a counter shared between threads, saturated.
 *
 * Single writer: only one thread calls it on a given counter; any thread may
 * read the counter at the same time. Relaxed ordering: no other data depends
 * on the value of a counter.
 *
 * @param[in,out] counter Counter to increase.
 * @param amount Value to add (1 by default).
 */
inline void saturating_increment(std::atomic<std::uint32_t>& counter, std::uint32_t amount = 1)
{
    counter.store(saturating_add(counter.load(std::memory_order_relaxed), amount),
                  std::memory_order_relaxed);
}

} // namespace ef::core

#endif /* CORE_SATURATING_HPP */

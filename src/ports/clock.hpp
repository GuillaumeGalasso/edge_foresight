/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file clock.hpp
 * @brief Clock port: monotonic time since start.
 */

#ifndef PORTS_CLOCK_HPP
#define PORTS_CLOCK_HPP

#include <chrono>
#include <cstdint>
#include <limits>

namespace ef
{

/**
 * @brief Source of monotonic time.
 *
 * The only time source of the core: the clocks of the standard library are never used.
 * Thread-safe: may be called from any thread.
 */
class Clock
{
  public:
    Clock(const Clock&) = delete;
    Clock& operator=(const Clock&) = delete;

    /**
     * @brief Time elapsed since start.
     * @return Duration in microseconds, never smaller than the value returned by a previous call.
     * @relation(SW-CLK-001, scope=function)
     */
    [[nodiscard]] virtual std::chrono::microseconds now_us() const = 0;

  protected:
    Clock() = default;
    ~Clock() = default;
};

// Records store time as std::uint64_t microseconds; the conversion relies on this.
static_assert(std::numeric_limits<std::chrono::microseconds::rep>::is_signed &&
                  std::numeric_limits<std::chrono::microseconds::rep>::digits <=
                      std::numeric_limits<std::int64_t>::digits,
              "std::chrono::microseconds must fit in a signed 64-bit integer");

} // namespace ef

#endif // PORTS_CLOCK_HPP
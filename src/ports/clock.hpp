/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Clock port: monotonic time since start.
 */

#ifndef PORTS_CLOCK_HPP
#define PORTS_CLOCK_HPP

#include <cstdint>

namespace ef
{

/**
 * @brief Source of monotonic time.
 *
 * Safe to call from any thread. Never fails, so it returns its value directly.
 * Not copyable.
 */
class Clock
{
  public:
    Clock(const Clock&) = delete;
    Clock& operator=(const Clock&) = delete;

    /**
     * @brief Time elapsed since start.
     *
     * Returns immediately. Successive calls never return a smaller value.
     * A 64-bit count of microseconds does not wrap within the life of the device.
     *
     * @return Time since start, in microseconds.
     *
     * @relation(SW-CLK-001, scope=function)
     */
    virtual std::uint64_t now_us() const = 0;

  protected:
    Clock() = default;
    ~Clock() = default;
};

} // namespace ef

#endif /* PORTS_CLOCK_HPP */
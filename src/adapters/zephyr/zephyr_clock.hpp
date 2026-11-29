/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyr_clock.hpp
 * @brief Clock adapter on the Zephyr hardware cycle counter.
 *
 * @relation(SW-CLKA-001, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_ZEPHYR_CLOCK_HPP
#define ADAPTERS_ZEPHYR_ZEPHYR_CLOCK_HPP

#include <chrono>

#include "ports/clock.hpp"

namespace ef::adapter::zephyr
{

/**
 * @brief Clock port implemented on the 64-bit hardware cycle counter of the RTOS.
 *
 * The cycle counter gives microsecond resolution on every target, whereas the
 * system tick is only 10 ms on the simulator. It counts from start-up and
 * never wraps in practice (64 bits).
 *
 * Thread-safe: may be called from any thread. Needs a timer driver with a
 * 64-bit cycle counter (CONFIG_TIMER_HAS_64BIT_CYCLE_COUNTER).
 */
class ZephyrClock final : public Clock
{
  public:
    ZephyrClock() = default;

    /**
     * @brief Time elapsed since start-up, read on the hardware cycle counter.
     * @return Duration in microseconds, rounded down; never smaller than a previous value.
     * @relation(SW-CLKA-001, scope=function)
     */
    [[nodiscard]] std::chrono::microseconds now_us() const override;
};

} // namespace ef::adapter::zephyr

#endif // ADAPTERS_ZEPHYR_ZEPHYR_CLOCK_HPP
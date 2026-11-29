/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_clock.hpp
 * @brief Fake of the clock port: time advanced by the test.
 */

#ifndef FAKES_FAKE_CLOCK_HPP
#define FAKES_FAKE_CLOCK_HPP

#include <chrono>

#include "ports/clock.hpp"
#include "ports/status.hpp"

namespace ef::test
{

/**
 * @brief Clock whose time only moves when the test advances it.
 *
 * Starts at zero. Reading the time never changes it, as with a real clock, so
 * tests never depend on how many times the code under test reads the clock.
 * Not thread-safe: tests drive it from one thread.
 */
class FakeClock final : public Clock
{
public:
    FakeClock() = default;

    /// @return The current time set by the test, in microseconds.
    [[nodiscard]] std::chrono::microseconds now_us() const override;

    /**
     * @brief Moves the time forward.
     * @param[in] delta Duration to add; must not be negative (SW-CLK-001).
     * @retval Status::Ok The time moved forward by @p delta.
     * @retval Status::InvalidArgument @p delta is negative; the time is unchanged.
     */
    [[nodiscard]] Status advance(std::chrono::microseconds delta);

private:
    std::chrono::microseconds now_us_{0}; ///< Current time, only changed by advance().
};

} // namespace ef::test

#endif // FAKES_FAKE_CLOCK_HPP

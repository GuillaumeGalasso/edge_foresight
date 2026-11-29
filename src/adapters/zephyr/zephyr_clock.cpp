/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyr_clock.cpp
 * @brief Clock adapter on the Zephyr hardware cycle counter.
 */

#include "adapters/zephyr/zephyr_clock.hpp"

#include <cstdint>
#include <zephyr/kernel.h>

namespace ef::adapter::zephyr
{

std::chrono::microseconds ZephyrClock::now_us() const
{
    // Cycles converted with the real counter frequency, rounded down.
    const std::uint64_t elapsed_us = k_cyc_to_us_floor64(k_cycle_get_64());

    // Unsigned to signed: explicit and safe, as clock.hpp checks that the
    // duration representation is a signed 64-bit integer.
    return std::chrono::microseconds{static_cast<std::chrono::microseconds::rep>(elapsed_us)};
}

} // namespace ef::adapter::zephyr
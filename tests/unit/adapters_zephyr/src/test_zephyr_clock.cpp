/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_zephyr_clock.cpp
 * @brief Clock port contract suite, run on the Zephyr clock adapter (ADR-0008).
 */

#include <chrono>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "adapters/zephyr/zephyr_clock.hpp"
#include "contract/clock/clock_contract.hpp"

using namespace std::chrono_literals;
using ef::adapter::zephyr::ZephyrClock;
namespace contract = ef::test::clock_contract;

ZTEST_SUITE(clock_contract_on_zephyr, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(clock_contract_on_zephyr, test_never_decreases)
{
    const ZephyrClock clock;
    contract::check_never_decreases(clock);
}

/// @relation(SW-CLKA-001, scope=function)
ZTEST(clock_contract_on_zephyr, test_follows_elapsed_time)
{
    const ZephyrClock clock;
    // Busy wait: real time passes on the hardware cycle counter; exact to the microsecond.
    contract::check_follows_elapsed_time(
        clock, [](std::chrono::microseconds elapsed)
        { k_busy_wait(static_cast<std::uint32_t>(elapsed.count())); }, 10ms, 1us);
}

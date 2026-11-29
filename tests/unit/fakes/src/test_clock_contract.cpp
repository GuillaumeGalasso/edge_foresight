/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_clock_contract.cpp
 * @brief Clock port contract suite, run on the fake clock (ADR-0008).
 */

#include <chrono>

#include <zephyr/ztest.h>

#include "contract/clock/clock_contract.hpp"
#include "fakes/fake_clock.hpp"
#include "ports/status.hpp"

using namespace std::chrono_literals;
using ef::Status;
using ef::test::FakeClock;
namespace contract = ef::test::clock_contract;

ZTEST_SUITE(clock_contract_on_fake, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(clock_contract_on_fake, test_never_decreases)
{
    const FakeClock fake;
    contract::check_never_decreases(fake);
}

ZTEST(clock_contract_on_fake, test_follows_elapsed_time)
{
    FakeClock fake;
    contract::check_follows_elapsed_time(
        fake, [&fake](std::chrono::microseconds elapsed)
        { zassert_equal(fake.advance(elapsed), Status::Ok); }, 10ms, 0us);
}

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_fake_clock.cpp
 * @brief Unit tests of the fake clock.
 */

#include <chrono>

#include <zephyr/ztest.h>

#include "fakes/fake_clock.hpp"
#include "ports/clock.hpp"
#include "ports/status.hpp"

using namespace std::chrono_literals;
using ef::Clock;
using ef::Status;
using ef::test::FakeClock;

ZTEST_SUITE(fake_clock, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(fake_clock, test_starts_at_zero)
{
    const FakeClock fake;
    const Clock& clock = fake;

    zassert_equal(clock.now_us().count(), 0);
}

ZTEST(fake_clock, test_reading_does_not_move_time)
{
    FakeClock fake;
    zassert_equal(fake.advance(5us), Status::Ok);
    const Clock& clock = fake;

    zassert_equal(clock.now_us().count(), clock.now_us().count());
}

ZTEST(fake_clock, test_advance_adds_the_duration)
{
    FakeClock fake;
    const Clock& clock = fake;

    zassert_equal(fake.advance(10ms), Status::Ok);
    zassert_equal(fake.advance(250us), Status::Ok);

    zassert_equal(clock.now_us().count(), 10'250);
}

ZTEST(fake_clock, test_negative_advance_is_rejected_and_time_unchanged)
{
    FakeClock fake;
    zassert_equal(fake.advance(1ms), Status::Ok);
    const Clock& clock = fake;

    zassert_equal(fake.advance(-1us), Status::InvalidArgument);

    zassert_equal(clock.now_us().count(), 1'000);
}

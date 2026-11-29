/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_clock.cpp
 * @brief Fake of the clock port: time advanced by the test.
 */

#include "fakes/fake_clock.hpp"

namespace ef::test
{

std::chrono::microseconds FakeClock::now_us() const
{
    return now_us_;
}

Status FakeClock::advance(std::chrono::microseconds delta)
{
    if (delta < std::chrono::microseconds::zero())
    {
        return Status::InvalidArgument;
    }
    now_us_ += delta;
    return Status::Ok;
}

} // namespace ef::test

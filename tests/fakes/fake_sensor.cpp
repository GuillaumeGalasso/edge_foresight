/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_sensor.cpp
 * @brief Fake of the sensor port: samples and failures chosen by the test.
 */

#include "fakes/fake_sensor.hpp"

#include <algorithm>

namespace ef::test
{

Status FakeSensor::start(SensorConfig config)
{
    if (started_)
    {
        return Status::InvalidArgument;
    }
    if (start_failure_ != Status::Ok)
    {
        const Status failure = start_failure_;
        start_failure_ = Status::Ok;
        return failure;
    }
    config_ = config;
    started_ = true;
    return Status::Ok;
}

Status FakeSensor::read(std::span<Sample> samples, std::size_t& count)
{
    count = 0;
    ++read_calls_;

    if (read_calls_ == failing_read_)
    {
        return read_failure_;
    }
    if (!started_)
    {
        return Status::Ok;
    }

    count = std::min(samples.size(), remaining());
    std::copy_n(samples_.begin() + static_cast<std::ptrdiff_t>(next_), count, samples.begin());
    next_ += count;
    return Status::Ok;
}

Status FakeSensor::stop()
{
    started_ = false;
    return Status::Ok;
}

void FakeSensor::load(std::span<const Sample> samples)
{
    samples_ = samples;
    next_ = 0;
}

void FakeSensor::fail_next_start(Status status)
{
    start_failure_ = status;
}

void FakeSensor::fail_on_read(std::size_t call, Status status)
{
    failing_read_ = call;
    read_failure_ = status;
}

} // namespace ef::test

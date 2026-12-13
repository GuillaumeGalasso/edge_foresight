/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file windower.cpp
 * @brief Windows: copy, lost samples, end time, release of the hop.
 */

#include "core/windower.hpp"

#include <chrono>
#include <cstdint>

namespace ef::core
{

Windower::Windower(SampleRing& ring) : ring_(ring) {}

/// @relation(SW-ACQ-004, scope=function)
Status Windower::start(WindowConfig config, std::uint32_t frequency_hz,
                       std::chrono::microseconds start_us)
{
    Status status = Status::IntegrityFailure;
    if ((config.length == 0) || (config.length > kMaxWindowLength) || (config.hop == 0) ||
        (config.hop > config.length) || (frequency_hz == 0))
    {
        status = Status::InvalidArgument;
    }
    else
    {
        ring_.discard_all();
        config_ = config;
        frequency_hz_ = frequency_hz;
        start_us_ = start_us;
        running_ = true;
        reference_set_ = false;

        status = Status::Ok;
    }

    return status;
}

void Windower::stop()
{
    if (running_)
    {
        running_ = false;
    }
}

/// @relation(SW-ACQ-004, scope=function)
/// @relation(SW-ACQ-007, scope=function)
Status Windower::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    Status status = Status::IntegrityFailure;

    ready = false;

    if (!running_)
    {
        status = Status::Ok;
    }
    else if (window.size() < config_.length)
    {
        status = Status::InvalidArgument;
    }
    else if (ring_.size() < config_.length)
    {
        status = Status::Ok;
    }
    else
    {
        for (std::uint32_t cpt = 0; cpt < config_.length; ++cpt)
        {
            BufferedSample batch = ring_.peek(cpt);
            window[cpt] = to_sample(batch);
        }

        // First window since start(): its first sample is the time reference.
        if (!reference_set_)
        {
            reference_set_ = true;
            reference_seq_num_ = window[0].seq_num;
        }

        // Information of the window.
        info.first_seq = window[0].seq_num;

        // Lost samples: span of the numbers minus the length, in 32 bits for the wrap.
        info.lost_samples =
            (window[config_.length - 1].seq_num - info.first_seq + 1) - config_.length;

        // End time: periods since the reference, in 32 bits for the wrap; the
        // duration is then 64 bits (seconds converted before the division).
        const std::uint32_t periods = window[config_.length - 1].seq_num - reference_seq_num_ + 1;
        const std::chrono::microseconds elapsed =
            std::chrono::microseconds{std::chrono::seconds{periods}} / frequency_hz_;
        info.end_us = static_cast<std::uint64_t>((start_us_ + elapsed).count());

        // Release the hop; the overlap stays for the next window.
        ring_.discard(config_.hop);

        ready = true;
        status = Status::Ok;
    }
    return status;
}

bool Windower::running() const
{
    return running_;
}

} // namespace ef::core

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file replay_sensor.cpp
 * @brief Sensor adapter that replays a recorded dataset, with fault injection.
 */

#include "adapters/replay/replay_sensor.hpp"

#include <algorithm>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ratio>
#include <span>

namespace
{

/// a − b, or 0 when b > a: an unsigned subtraction that never wraps.
template <std::unsigned_integral T> constexpr T saturating_sub(T a, T b)
{
    return (a > b) ? static_cast<T>(a - b) : T{0};
}

} // namespace

namespace ef::adapter::replay
{

ReplaySensor::ReplaySensor(const Clock& clock, Recording recording, ReplayConfig config)
    : clock_(clock), recording_(recording), config_(config)
{
}

/// @relation(SW-RPL-003, scope=function)
/// @relation(SW-RPL-004, scope=function)
Status ReplaySensor::start(SensorConfig config)
{
    Status status = Status::IntegrityFailure;

    if (state_ == State::Running)
    {
        // A second start() without stop() is a caller error.
        status = Status::InvalidArgument;
    }
    else if ((config_.fault == Fault::StopsResponding) && (config_.at_end == AtEnd::Restart))
    {
        // Unsupported combination: the fault counts positions in the recording, which
        // restart from 0 at each loop, so it would no longer count the samples delivered.
        status = Status::InvalidArgument;
    }
    else if (recording_.samples.empty())
    {
        // Nothing to replay; Restart would also read before the first sample.
        status = Status::InvalidArgument;
    }
    else if ((config.frequency_hz != recording_.frequency_hz) ||
             (config.range_g != recording_.range_g))
    {
        // The recording cannot be replayed at another rate or range.
        status = Status::InvalidArgument;
    }
    else if ((config_.fault != Fault::None) && (config_.fault != Fault::StopsResponding))
    {
        // Absent sensor: fails immediately. StopsResponding fails later, in read().
        status = Status::IoError;
    }
    else
    {
        state_ = State::Running;
        start_timestamp_us_ = clock_.now_us(); // time origin of the replay
        read_pos_ = 0;                         // replay from the first sample
        seq_offset_ = 0;                       // first loop: no shift of the numbers
        status = Status::Ok;
    }

    return status;
}

/// @relation(SW-RPL-001, scope=function)
/// @relation(SW-RPL-002, scope=function)
/// @relation(SW-RPL-003, scope=function)
Status ReplaySensor::read(std::span<Sample> samples, std::size_t& count)
{
    Status status = Status::IntegrityFailure;

    if (state_ != State::Running)
    {
        // Not started: nothing to deliver, not an error.
        status = Status::Ok;
        count = 0;
    }
    else if ((config_.fault == Fault::StopsResponding) && (read_pos_ >= config_.respond_samples))
    {
        // Simulated fault: the sensor has delivered its last sample.
        status = Status::IoError;
        count = 0;
    }
    else
    {
        // Periods elapsed since start(): elapsed_us × frequency_hz / 1 000 000.
        // Multiply before dividing to keep the sub-second part.
        const std::uint64_t now_us = static_cast<std::uint64_t>(clock_.now_us().count());
        const std::uint64_t start_us = static_cast<std::uint64_t>(start_timestamp_us_.count());
        const std::uint64_t elapsed_us = saturating_sub(now_us, start_us);
        const std::uint64_t elapsed_periods =
            elapsed_us * recording_.frequency_hz / std::micro::den;

        // Upper bound on what this read() may deliver: the room in the caller's buffer, and
        // never past the sample at which the sensor stops responding. Whether a sample is due
        // and the end of the recording are decided per sample, in the loop.
        std::size_t max_deliverable = samples.size();

        if (config_.fault == Fault::StopsResponding)
        {
            max_deliverable = std::min(
                max_deliverable,
                saturating_sub(static_cast<std::size_t>(config_.respond_samples), read_pos_));
        }

        // delivered: samples written in this read() so far; also the next free slot of the
        //            caller's buffer.
        // read_pos_: position of the next sample in the recording; advances with delivered.
        //
        // Invariant: samples[0 .. delivered-1] are real recorded samples, all due, contiguous.
        // The loop stops as soon as the next one would break it:
        //   - no room left (loop condition);
        //   - end of the recording in Stop mode (first break);
        //   - next sample not due yet (second break): numbers increase, so none after it is.
        std::size_t delivered = 0;

        while (delivered < max_deliverable)
        {
            // End of the recording: loop back or stop. After this block, read_pos_ is a valid
            // position, so the recording can be read without another bound check.
            if (read_pos_ >= recording_.samples.size())
            {
                if (config_.at_end == AtEnd::Restart)
                {
                    // Next loop: numbering continues right after the last number delivered.
                    // The shift is the span of recorded numbers (last − first + 1), not the
                    // sample count, which is smaller when the recording has gaps.
                    read_pos_ = 0;
                    seq_offset_ += (recording_.samples[recording_.samples.size() - 1].seq_num -
                                    recording_.samples[0].seq_num) +
                                   1;
                }
                else
                {
                    break;
                }
            }

            // Number this sample is delivered under: recorded number relative to the first one,
            // shifted by the loops already played. A sample is due once its period has elapsed.
            std::uint32_t delivered_seq =
                recording_.samples[read_pos_].seq_num + seq_offset_ - recording_.samples[0].seq_num;
            if (delivered_seq >= elapsed_periods)
            {
                break;
            }

            // Copy the whole sample, then replace its number: gaps stay visible to the core
            // as jumps in seq_num, never as invented samples.
            samples[delivered] = recording_.samples[read_pos_];
            samples[delivered].seq_num = delivered_seq;
            ++read_pos_;
            ++delivered;
        }

        count = delivered;
        status = Status::Ok;
    }

    return status;
}

Status ReplaySensor::stop()
{
    state_ = State::Stopped;
    return Status::Ok;
}

} // namespace ef::adapter::replay
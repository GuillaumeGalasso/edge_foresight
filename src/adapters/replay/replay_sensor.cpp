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

Status ReplaySensor::start(SensorConfig config)
{
    Status status = Status::IntegrityFailure;

    if (state_ == State::Running)
    {
        // A second start() without stop() is a caller error.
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
        status = Status::Ok;
    }

    return status;
}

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

        // Upper bounds on what this read() may deliver.
        // due_by_position over-estimates when the recording has a gap (numbers run ahead of
        // positions): the exact "due" test is done per sample in the loop below.
        const std::uint64_t due_by_position =
            saturating_sub(elapsed_periods, static_cast<std::uint64_t>(read_pos_));
        const std::uint64_t room = samples.size();
        const std::uint64_t left =
            saturating_sub(static_cast<std::uint64_t>(recording_.samples.size()),
                           static_cast<std::uint64_t>(read_pos_));

        std::size_t max_deliverable = 0;
        if (config_.at_end == AtEnd::Restart)
        {
            // Restart does not stop at the end of the recording.
            max_deliverable = static_cast<std::size_t>(std::min({due_by_position, room}));
        }
        else
        {
            max_deliverable = static_cast<std::size_t>(std::min({due_by_position, room, left}));
        }

        if (config_.fault == Fault::StopsResponding)
        {
            // Never deliver past the sample at which the sensor stops responding.
            max_deliverable = std::min(
                max_deliverable,
                saturating_sub(static_cast<std::size_t>(config_.respond_samples), read_pos_));
        }

        // delivered: samples written in this read() so far; also the next free slot of
        //            the output buffer.
        // Position read in the recording: read_pos_ + delivered.
        //
        // Invariant: samples[0 .. delivered-1] are real recorded samples, all due, contiguous.
        // The loop stops as soon as the next one would break it: no room left, end of the
        // recording, or next sample not due yet (numbers increase, so none after it is due).
        std::size_t delivered = 0;

        while ((delivered < max_deliverable) &&
               ((read_pos_ + delivered) < recording_.samples.size()) &&
               (recording_.samples[read_pos_ + delivered].seq_num < elapsed_periods))
        {
            // TODO(Restart): known incomplete. The bound above stops the loop at the end of
            // the recording, so this branch is never reached mid-read.
            if ((config_.at_end == AtEnd::Restart) && (read_pos_ >= recording_.samples.size()))
            {
                read_pos_ = 0;
            }

            samples[delivered] = recording_.samples[read_pos_ + delivered];
            ++delivered;
        }

        read_pos_ += delivered;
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
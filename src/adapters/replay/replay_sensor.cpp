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
    this->state_ = State::Stopped;
}

Status ReplaySensor::start(SensorConfig config)
{
    Status status = Status::IntegrityFailure;

    /* Parameters check  */

    /* Check error cases */

    /* Sensor is already running */
    if (this->state_ == State::Running)
    {
        status = Status::InvalidArgument;
    }
    /* Sensor config argument parameters are different from the recording ones */
    else if ((config.frequency_hz != this->recording_.frequency_hz) ||
             (config.range_g != this->recording_.range_g))
    {
        status = Status::InvalidArgument;
    }
    /* Sensor fault status present (exept StopsResponding as the simulated error is raised when the
     * sample amount is reached)*/
    else if ((this->config_.fault != Fault::None) &&
             (this->config_.fault != Fault::StopsResponding))
    {
        status = Status::IoError;
    }
    /* Sensor status and recording parameters are OK */
    else
    {
        /* Start the sensor */
        this->state_ = State::Running;

        /* Get current timestamp */
        this->start_timestamp_us_ = this->clock_.now_us();

        /* Reset sample index */
        this->sample_current_index_ = 0;
        status = Status::Ok;
    }

    return status;
}

Status ReplaySensor::read(std::span<Sample> samples, std::size_t& count)
{
    Status status = Status::IntegrityFailure;
    size_t max_sample_per_period = 0;

    /* Check parameters */

    /* Check limit cases */

    /* Sensor is not running */
    if (this->state_ != State::Running)
    {
        /* Status is OK and 0 sample read */
        status = Status::Ok;
        count = 0;
    }
    /* Simulated sensor has to stop as fault index is already reached */
    else if ((this->config_.fault == Fault::StopsResponding) &&
             (this->sample_current_index_ >= this->config_.respond_samples))
    {
        /* Sensor is now in IO error */
        status = Status::IoError;

        /* 0 sample read */
        count = 0;
    }
    else
    {
        /* Read samples */

        /* Get number of elapsed sample acquisition periods
         * elapsed_periods = (current_timestamp_us - start_timestamp_us) × frequency_hz / 1 000 000
         */
        const std::uint64_t now_us = static_cast<std::uint64_t>(clock_.now_us().count());
        const std::uint64_t start_us = static_cast<std::uint64_t>(start_timestamp_us_.count());
        const std::uint64_t elapsed_us = saturating_sub(now_us, start_us);
        const std::uint64_t elapsed_periods =
            elapsed_us * recording_.frequency_hz / std::micro::den;

        /* Get the maximum samples that can be copied to the destination buffer */
        const std::uint64_t due =
            saturating_sub(elapsed_periods, static_cast<std::uint64_t>(sample_current_index_));
        const std::uint64_t room = samples.size();
        const std::uint64_t left =
            saturating_sub(static_cast<std::uint64_t>(recording_.samples.size()),
                           static_cast<std::uint64_t>(sample_current_index_));

        max_sample_per_period = static_cast<std::size_t>(std::min({due, room, left}));

        /* Check is the sensor is going to simulate a fault on the current acquisition */
        if (this->config_.fault == Fault::StopsResponding)
        {
            max_sample_per_period =
                std::min(max_sample_per_period,
                         saturating_sub(static_cast<std::size_t>(config_.respond_samples),
                                        sample_current_index_));
        }

        /* Copy the samples */
        std::ranges::copy(
            this->recording_.samples.subspan(sample_current_index_, max_sample_per_period),
            samples.begin());

        for (size_t loop_idx = 0; loop_idx < max_sample_per_period; ++loop_idx)
        {
            samples[loop_idx] = this->recording_.samples[this->sample_current_index_ + loop_idx];
        }

        /* Update the counters */
        sample_current_index_ += max_sample_per_period;
        count = max_sample_per_period;

        status = Status::Ok;
    }

    return status;
}

Status ReplaySensor::stop()
{
    /* Replay sensor is stopped */
    this->state_ = State::Stopped;
    return Status::Ok;
}

} // namespace ef::adapter::replay
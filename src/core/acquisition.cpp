/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file acquisition.cpp
 * @brief Facade of the acquisition: start and stop order, delegation.
 */

#include "core/acquisition.hpp"

namespace ef::core
{

Acquisition::Acquisition(Sensor& sensor, const Clock& clock, Log& log)
    : clock_(clock), log_(log, LogModule::Acquisition), ring_(), collector_(sensor, ring_, log_),
      windower_(ring_)
{
}

/// @relation(SW-ACQ-004, scope=function)
Status Acquisition::start(AcquisitionConfig config)
{
    Status status = Status::InvalidArgument;

    if (!windower_.running())
    {
        // Check silece periods parameter
        if (config.silence_periods > 0)
        {
            status = windower_.start(config.window, config.sensor.frequency_hz, clock_.now_us());
            if (status == Status::Ok)
            {
                status = collector_.start(config.sensor);
                if (status != Status::Ok)
                {
                    windower_.stop();
                }
                else
                {
                    // apply silence periods threshold from configuration
                    silence_threshold_us_ =
                        (std::chrono::microseconds{std::chrono::seconds{config.silence_periods}}) /
                        config.sensor.frequency_hz;

                    // Previous silence period is erased is any
                    silence_ongoing_ = false;

                    last_received_sample_time_us_ = clock_.now_us();

                    log_.info("Acquisition started");
                }
            }
        }
    }
    return status;
}
Status Acquisition::stop()
{
    Status status = Status::Ok;

    if (windower_.running())
    {
        status = collector_.stop();
        windower_.stop();
        log_.info("Acquisition stopped");
    }

    return status;
}
Status Acquisition::collect()
{
    const std::uint32_t sample_received_count_before = counters().collector.samples_received;
    const Status res = collector_.collect();
    const std::uint32_t sample_received_count_after = counters().collector.samples_received;

    if (sample_received_count_after != sample_received_count_before)
    {
        // Samples received from collector
        last_received_sample_time_us_ = clock_.now_us();

        // Handle silence period ending
        if (silence_ongoing_)
        {
            silence_ongoing_ = false;
            log_.info("Silence period ended");
        }
    }
    else
    {
        // No samples received from collector

        // Detect if the silence threshold is reached
        std::chrono::microseconds now = clock_.now_us();
        if ((now - last_received_sample_time_us_) >= silence_threshold_us_)

            // Handle new silence period
            if (!silence_ongoing_)
            {
                silence_ongoing_ = true;

                // Increement saturated counter for silence periods
                if (silence_periods_count_ < std::numeric_limits<std::uint32_t>::max())
                {
                    silence_periods_count_++;
                }

                // Log as warning
                log_.warning("New silence period started");
            }
    }

    return res;
}

Status Acquisition::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    return windower_.next_window(window, info, ready);
}

bool Acquisition::running() const
{
    return windower_.running();
}
AcquisitionCounters Acquisition::counters() const
{
    return AcquisitionCounters{
        .collector = collector_.counters(),
        .silences = silence_periods_count_,
    };
}
SensorFault Acquisition::fault() const
{
    SensorFault fault = collector_.fault();
    if (silence_ongoing_)
    {
        fault = SensorFault::Silent;
    }

    return fault;
}
std::size_t Acquisition::high_watermark() const
{
    return ring_.high_watermark();
}

} // namespace ef::core

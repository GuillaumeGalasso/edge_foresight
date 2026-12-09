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
                log_.info("Acquisition started");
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
    return collector_.collect();
}

Status Acquisition::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    return windower_.next_window(window, info, ready);
}

bool Acquisition::running() const
{
    return windower_.running();
}
CollectorCounters Acquisition::counters() const
{
    return collector_.counters();
}
SensorFault Acquisition::fault() const
{
    return collector_.fault();
}
std::size_t Acquisition::high_watermark() const
{
    return ring_.high_watermark();
}

} // namespace ef::core

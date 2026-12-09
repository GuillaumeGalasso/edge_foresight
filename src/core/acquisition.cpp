// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/acquisition.hpp"

namespace ef::core
{

Acquisition::Acquisition(Sensor& sensor, const Clock& clock, Log& log)
    : clock_(clock), log_(log, LogModule::Acquisition), ring_(), collector_(sensor, ring_, log_),
      window_(ring_)
{
}

Status Acquisition::start(AcquisitionConfig config)
{
    Status status = Status::InvalidArgument;

    if (!window_.running())
    {
        status = window_.start(config.window, config.sensor.frequency_hz, clock_.now_us());
        if (status == Status::Ok)
        {
            status = collector_.start(config.sensor);
            if (status != Status::Ok)
            {
                window_.stop();
            }
            else
            {
                // start sequence successful
                log_.info("Acqusition started successfully.");
            }
        }
    }
    return status;
}
Status Acquisition::stop()
{
    Status status = Status::Ok;

    if (window_.running())
    {
        status = collector_.stop();
        window_.stop();
    }

    return status;
}
Status Acquisition::collect()
{
    return collector_.collect();
}

Status Acquisition::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    return window_.next_window(window, info, ready);
}

bool Acquisition::running() const
{
    return window_.running();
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

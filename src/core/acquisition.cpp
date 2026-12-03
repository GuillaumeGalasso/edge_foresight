#include "acquisition.hpp"
#include "ports/status.hpp"

namespace ef::core
{

Status Acquisition::start(AcquisitionConfig config)
{
    return Status::Ok;
}

Status Acquisition::stop()
{
    return Status::Ok;
}

Status Acquisition::collect()
{
    return Status::Ok;
}

Status Acquisition::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    return Status::Ok;
}

bool Acquisition::running() const
{
    return true;
}

CollectorCounters Acquisition::counters() const
{
    return CollectorCounters{};
}

SensorFault Acquisition::fault() const
{
    return SensorFault::None;
}

std::size_t Acquisition::high_watermark() const
{
    return 0;
}

} // namespace ef::core
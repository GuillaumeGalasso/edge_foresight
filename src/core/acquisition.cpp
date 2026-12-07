// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/acquisition.hpp"

namespace ef::core
{

Acquisition::Acquisition(Sensor& /*sensor*/, const Clock& /*clock*/, Log& /*log*/) {}

Status Acquisition::start(AcquisitionConfig /*config*/)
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

Status Acquisition::next_window(std::span<Sample> /*window*/, WindowInfo& /*info*/, bool& ready)
{
    ready = false;
    return Status::Ok;
}

bool Acquisition::running() const
{
    return false;
}
CollectorCounters Acquisition::counters() const
{
    return {};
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

#include "sample_collector.hpp"
#include "acquisition_types.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

Status SampleCollector::start(SensorConfig config)
{
    return Status::Ok;
}
Status SampleCollector::stop()
{
    return Status::Ok;
}

Status SampleCollector::collect()
{
    return Status::Ok;
}

CollectorCounters SampleCollector::counters() const
{
    return CollectorCounters{};
}

SensorFault SampleCollector::fault() const
{
    return SensorFault::None;
}

} // namespace ef::core
// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/sample_collector.hpp"

namespace ef::core
{

SampleCollector::SampleCollector(Sensor& /*sensor*/, SampleRing& /*ring*/, ModuleLog& /*log*/) {}

Status SampleCollector::start(SensorConfig /*config*/)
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
    return {};
}
SensorFault SampleCollector::fault() const
{
    return SensorFault::None;
}

} // namespace ef::core

#ifndef CORE_BUFFER_SAMPLE_HPP
#define CORE_BUFFER_SAMPLE_HPP

#include <cstddef>

#include "acquisition_types.hpp"
#include "module_log.hpp"
#include "ports/sensor.hpp"

namespace ef::core
{

class SampleCollector // non copiable
{
  public:
    static constexpr std::size_t kReadBatch = 32;
    static constexpr std::size_t kMaxReadsPerCollect = 8;

    SampleCollector(Sensor& sensor, SampleRing::Writer& writer, ModuleLog& log);
    Status start(SensorConfig config);
    Status stop();
    Status collect();
    [[nodiscard]] CollectorCounters counters() const;
    [[nodiscard]] SensorFault fault() const;
};

} // namespace ef::core

#endif /* CORE_BUFFER_SAMPLE_HPP */

#ifndef CORE_SAMPLE_COLLECTOR_HPP
#define CORE_SAMPLE_COLLECTOR_HPP

#include <cstddef>
#include <span>

#include "acquisition_types.hpp"
#include "ports/clock.hpp"
#include "ports/log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

class Acquisition // non copiable
{
  public:
    Acquisition(Sensor& sensor, const Clock& clock, Log& log);
    Status start(AcquisitionConfig config);
    Status stop();
    Status collect();
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);
    [[nodiscard]] bool running() const;
    [[nodiscard]] CollectorCounters counters() const;
    [[nodiscard]] SensorFault fault() const;
    [[nodiscard]] std::size_t high_watermark() const;
};

} // namespace ef::core

#endif /* CORE_SAMPLE_COLLECTOR_HPP */

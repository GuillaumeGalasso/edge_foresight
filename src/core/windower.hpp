#ifndef CORE_WINDOWER_HPP
#define CORE_WINDOWER_HPP

#include <chrono>
#include <cstdint>

#include "ports/sensor.hpp"
#include "ports/status.hpp"

#include "acquisition_types.hpp"

namespace ef::core
{

class Windower // non copiable
{
  public:
    explicit Windower(SampleRing::Reader& reader);
    Status start(WindowConfig config, std::uint32_t frequency_hz,
                 std::chrono::microseconds start_us);
    void stop();
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);
};

} // namespace ef::core

#endif /* CORE_WINDOWER_HPP */

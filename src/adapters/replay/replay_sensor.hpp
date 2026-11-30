#ifndef ADAPTERS_REPLAY_REPLAY_SENSOR_HPP
#define ADAPTERS_REPLAY_REPLAY_SENSOR_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "adapters/replay/recording.hpp"
#include "ports/clock.hpp"
#include "ports/sensor.hpp"

namespace ef::adapter::replay
{

enum class State : std::uint8_t
{
    Running,
    Stopped
};

enum class AtEnd : std::uint8_t
{
    Stop,
    Restart
};
enum class Fault : std::uint8_t
{
    None,
    Absent,
    StopsResponding
};

struct ReplayConfig
{
    AtEnd at_end;                  // fin de l'enregistrement
    Fault fault;                   // panne injectée
    std::uint32_t respond_samples; // StopsResponding : échantillons livrés avant la panne
};

class ReplaySensor final : public Sensor
{
  public:
    ReplaySensor(const Clock& clock, Recording recording, ReplayConfig config);
    Status start(SensorConfig config) override;
    Status read(std::span<Sample> samples, std::size_t& count) override;
    Status stop() override;

  private:
    const Clock& clock_;
    Recording recording_;
    ReplayConfig config_;
    State state_;
    std::chrono::microseconds start_timestamp_us_;
    size_t sample_current_index_;
};

} // namespace ef::adapter::replay

#endif /* ADAPTERS_REPLAY_REPLAY_SENSOR_HPP */
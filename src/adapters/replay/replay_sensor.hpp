#ifndef ADAPTERS_REPLAY_REPLAY_SENSOR_HPP
#define ADAPTERS_REPLAY_REPLAY_SENSOR_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "adapters/replay/recording.hpp"
#include "ports/clock.hpp"
#include "ports/sensor.hpp"

namespace ef::adapter::replay
{

/// What the replay does after the last sample of the recording.
enum class AtEnd : std::uint8_t
{
    Stop,   ///< Deliver nothing more; read() keeps returning Ok with no sample.
    Restart ///< Loop to the first sample; sequence numbers keep increasing.
};

/// Fault injected by the replay, to test how the core reacts.
enum class Fault : std::uint8_t
{
    None,           ///< Healthy sensor.
    Absent,         ///< start() fails: the sensor does not answer at all.
    StopsResponding ///< read() fails once respond_samples samples have been delivered.
};

/// Replay behaviour, fixed at construction (like a driver configuration structure).
struct ReplayConfig
{
    AtEnd at_end;                  ///< Behaviour at the end of the recording.
    Fault fault;                   ///< Injected fault.
    std::uint32_t respond_samples; ///< StopsResponding: samples delivered before the fault.
};

/**
 * @brief Sensor adapter that replays a recording at its recorded rate.
 *
 * A sample is delivered once its period has elapsed since start(), measured on the injected
 * clock; gaps in the recording are kept and let their periods pass.
 */
class ReplaySensor final : public Sensor
{
  public:
    ReplaySensor(const Clock& clock, Recording recording, ReplayConfig config);

    Status start(SensorConfig config) override;
    Status read(std::span<Sample> samples, std::size_t& count) override;
    Status stop() override;

  private:
    /// Acquisition state; only the replay itself needs it.
    enum class State : std::uint8_t
    {
        Stopped,
        Running
    };

    const Clock& clock_;  ///< Time source for pacing; must outlive the replay.
    Recording recording_; ///< Samples to replay; the data must outlive the replay.
    ReplayConfig config_; ///< End-of-recording behaviour and injected fault.
    State state_{State::Stopped};
    std::chrono::microseconds start_timestamp_us_{0}; ///< Time origin, set by start().
    std::size_t read_pos_{0}; ///< Position of the next sample to deliver in the recording.
    std::uint32_t seq_offset_{
        0}; ///< Added to delivered sequence numbers (grows by one loop each Restart).
};

} // namespace ef::adapter::replay

#endif /* ADAPTERS_REPLAY_REPLAY_SENSOR_HPP */
/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file replay_sensor.hpp
 * @brief Sensor adapter that replays a recorded dataset, with fault injection.
 *
 * @relation(SW-RPL-001, scope=file)
 * @relation(SW-RPL-002, scope=file)
 * @relation(SW-RPL-003, scope=file)
 * @relation(SW-RPL-004, scope=file)
 */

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
 * @brief Sensor port implemented by replaying a recording at its recorded rate.
 *
 * Pacing: a sample is due once its period has elapsed since start(), measured on
 * the injected clock. Its delivered sequence number is its recorded number minus
 * the first recorded number, plus one recording span per completed loop: the
 * numbering starts at 0 at each start(), and samples missing from the recording
 * are not replaced, so their periods pass and the core sees a jump in the numbers.
 *
 * Refused configurations (start() returns InvalidArgument): an empty recording,
 * a rate or range other than the recording's, and the StopsResponding fault
 * combined with Restart.
 *
 * Not thread-safe, like the port. The clock and the recording data must outlive
 * the replay.
 */
class ReplaySensor final : public Sensor
{
  public:
    /**
     * @param[in] clock     Time source for pacing; kept by reference.
     * @param[in] recording Samples to replay; the data is not copied.
     * @param[in] config    End-of-recording behaviour and injected fault.
     */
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

    const Clock& clock_;                              ///< Time source for pacing.
    Recording recording_;                             ///< Samples to replay.
    ReplayConfig config_;                             ///< End behaviour and injected fault.
    State state_{State::Stopped};                     ///< Acquisition state.
    std::chrono::microseconds start_timestamp_us_{0}; ///< Time origin, set by start().
    std::size_t read_pos_{0};     ///< Position of the next sample to deliver in the recording.
    std::uint32_t seq_offset_{0}; ///< Added to delivered numbers; one recording span per loop.
};

} // namespace ef::adapter::replay

#endif /* ADAPTERS_REPLAY_REPLAY_SENSOR_HPP */

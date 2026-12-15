/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file sample_collector.hpp
 * @brief Reads the sensor port, checks the sequence numbers and fills the ring
 * buffer.
 *
 * @relation(SW-ACQ-001, scope=file)
 * @relation(SW-ACQ-002, scope=file)
 * @relation(SW-ACQ-003, scope=file)
 */

#ifndef CORE_SAMPLE_COLLECTOR_HPP
#define CORE_SAMPLE_COLLECTOR_HPP

#include <cstddef>
#include <cstdint>

#include "core/acquisition_types.hpp"
#include "core/module_log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/**
 * @brief Producer side of the acquisition: the only one to push into the ring
 * buffer.
 *
 * Passive: does nothing between calls. Not copyable; the sensor, the ring buffer
 * and the module log must outlive it.
 */
class SampleCollector
{
  public:
    static constexpr std::size_t kReadBatch = 32;         ///< Samples asked per read.
    static constexpr std::size_t kMaxReadsPerCollect = 8; ///< Reads per collect() at most.

    /// @param sensor Sensor port, started and read. @param ring Ring buffer it pushes into.
    /// @param log Log of the acquisition module.
    SampleCollector(Sensor& sensor, SampleRing& ring, ModuleLog& log);
    SampleCollector(const SampleCollector&) = delete;
    SampleCollector& operator=(const SampleCollector&) = delete;

    /**
     * @brief Starts the sensor; the next sample received becomes the reference
     * of the sequence check.
     * @retval Ok Started.
     * @retval InvalidArgument Already started.
     * @return Otherwise, the status of the sensor start; nothing changed.
     */
    Status start(SensorConfig config);

    /**
     * @brief Stops the sensor. Can be called again: Ok when already stopped.
     * @return The status of the sensor stop; stopped in any case.
     */
    Status stop();

    /**
     * @brief Reads at most kMaxReadsPerCollect batches of kReadBatch samples,
     * checks their numbers and pushes them, or drops and counts them when the
     * ring buffer is full. Reading stops early once the sensor is drained.
     * @retval Ok Read done, or not started (nothing read).
     * @return Otherwise, the status of the failed read: counted, fault raised.
     */
    Status collect();

    /// @return Health counters, cumulative since construction. May be called from another
    /// thread than collect(), at any time: each counter is read whole, the set is not a
    /// snapshot taken at one instant.
    [[nodiscard]] CollectorCounters counters() const;

    /// @return State of the sensor. May be called from another thread than collect().
    [[nodiscard]] SensorFault fault() const;

  private:
    Sensor& sensor_;      ///< Not owned.
    SampleRing& ring_;    ///< Not owned; pushed into only.
    ModuleLog& log_;      ///< Not owned.
    bool running_{false}; ///< Between a successful start() and stop().
    std::atomic<SensorFault> fault_{SensorFault::None}; ///< State of the sensor.
    std::uint32_t last_received_seq_num_{0};            ///< Number of the last sample received.
    bool first_sample_arrived_{false};                  ///< False until the reference of this run.
    bool overflowing_{false};                           ///< Inside an overflow episode.

    std::atomic<std::uint32_t> sequence_gaps_{0};
    std::atomic<std::uint32_t> overflow_drops_{0};
    std::atomic<std::uint32_t> read_errors_{0};
    std::atomic<std::uint32_t> samples_received_{0}; // boucle, ne sature pas
    std::atomic<std::uint32_t> samples_acquired_{0};
    std::atomic<std::uint32_t> gap_events_{0};
    std::atomic<std::uint32_t> overflow_episodes_{0};
};

} // namespace ef::core

#endif /* CORE_SAMPLE_COLLECTOR_HPP */

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file acquisition.hpp
 * @brief Facade of the acquisition: one start and one stop for the collector,
 * the ring buffer and the windower.
 *
 * @relation(SW-ACQ-004, scope=file)
 * @relation(SW-ACQ-006, scope=file)
 */

#ifndef CORE_ACQUISITION_HPP
#define CORE_ACQUISITION_HPP

#include <chrono>
#include <cstddef>
#include <span>

#include "core/acquisition_types.hpp"
#include "core/module_log.hpp"
#include "core/sample_collector.hpp"
#include "core/windower.hpp"
#include "ports/clock.hpp"
#include "ports/log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/**
 * @brief Entry point of the acquisition (facade).
 *
 * Owns the ring buffer, the collector, the windower and the module log, and
 * wires them together: everything starts or nothing does, everything stops
 * together. Passive. Not copyable; the sensor, the clock and the log must
 * outlive it.
 */
class Acquisition
{
  public:
    /// @param sensor Sensor port, given to the collector. @param clock Time origin at start.
    /// @param log Log port, wrapped in the acquisition module log.
    Acquisition(Sensor& sensor, const Clock& clock, Log& log);
    Acquisition(const Acquisition&) = delete;
    Acquisition& operator=(const Acquisition&) = delete;

    /**
     * @brief Checks the window shape, takes the time origin, then starts the
     * sensor. Logged when started.
     * @retval Ok Started.
     * @retval InvalidArgument Already started, or invalid window shape (the
     * sensor is not started).
     * @return Otherwise, the status of the sensor start; everything stays stopped.
     */
    Status start(AcquisitionConfig config);

    /**
     * @brief Stops the sensor, then the windower; logged when it was running.
     * Can be called again.
     * @return The status of the sensor stop; stopped in any case.
     */
    Status stop();

    /// Collects the samples available, and detects the silence; see SampleCollector::collect().
    /// Producer side: on the acquisition thread, with start() and stop().
    Status collect();

    /// Delivers the next complete window; see Windower::next_window(). Consumer side: on the
    /// processing thread.
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);

    /// @return True between a successful start() and stop().
    [[nodiscard]] bool running() const;

    /// @return Health counters of the collector and of the acquisition. May be called from
    /// another thread than collect(), at any time (see SampleCollector::counters()).
    [[nodiscard]] AcquisitionCounters counters() const;

    /// @return State of the sensor: Silent first, then the state seen by the collector. May be
    /// called from another thread than collect(), at any time.
    [[nodiscard]] SensorFault fault() const;

    /// @return Highest fill level of the ring buffer since construction.
    [[nodiscard]] std::size_t high_watermark() const;

  private:
    // Declaration order is construction order: each part after what it refers to.
    const Clock& clock_;        ///< Not owned; read at start only.
    ModuleLog log_;             ///< Log of the acquisition module.
    SampleRing ring_{};         ///< Between the collector and the windower.
    SampleCollector collector_; ///< Producer: refers to ring_ and log_.
    Windower windower_;         ///< Consumer: refers to ring_.
    std::chrono::microseconds last_received_sample_time_us_{0};
    std::chrono::microseconds silence_threshold_us_{0};
    std::atomic<std::uint32_t> silence_periods_count_{0};
    std::atomic<bool> silence_ongoing_{false};
};

} // namespace ef::core

#endif /* CORE_ACQUISITION_HPP */

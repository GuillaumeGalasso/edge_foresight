/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file application.hpp
 * @brief Application: start-up sequence, processing of the windows and
 * reaction to the events that change the operating state.
 *
 * @relation(SW-APP-001, scope=file)
 * @relation(SW-APP-002, scope=file)
 * @relation(SW-APP-003, scope=file)
 * @relation(SW-APP-004, scope=file)
 * @relation(SW-APP-005, scope=file)
 */

#ifndef CORE_APPLICATION_HPP
#define CORE_APPLICATION_HPP

#include <array>
#include <cstdint>

#include "core/acquisition.hpp"
#include "core/acquisition_types.hpp"
#include "core/reference_detector.hpp"
#include "core/results.hpp"
#include "core/state_machine.hpp"
#include "ports/clock.hpp"
#include "ports/log.hpp"
#include "ports/operating_state.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"
#include "ports/transport.hpp"

namespace ef::core
{

/// Configuration of Application::start().
struct ApplicationConfig
{
    AcquisitionConfig acquisition; ///< Sensor, windows and silence time-out.
    float threshold_mg;            ///< Threshold of the reference detector, in mg.
};

/**
 * @brief Top of the core: owns the acquisition, the reference detector, the
 * results and the state machine, and drives them.
 *
 * Passive: the caller sets the pace by calling step(); no thread here. The log,
 * the clock and the transport are ready before construction (composition
 * root). Not copyable; the ports must outlive it.
 */
class Application
{
  public:
    /// @param sensor Sensor port. @param clock Clock port. @param log Log port.
    /// @param transport Transport port the detection records are published to.
    Application(Sensor& sensor, const Clock& clock, Log& log, Transport& transport);

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /**
     * @brief Runs the start-up sequence: starts the sensor (acquisition), then
     * configures the detector, then enters Running, or Degraded when the
     * transport is not connected.
     *
     * Failures enter Fault, with the cause: the acquisition refusing its
     * configuration, or the detector refusing its threshold, is
     * InvalidConfiguration; any other acquisition failure is SensorStartFailed.
     * Whatever started is stopped again. The configuration is kept for recover().
     *
     * @retval Ok Running or Degraded.
     * @retval InvalidArgument Already started (state other than Initializing, or a previous
     * start()), or a configuration refused (then in Fault).
     * @return Otherwise, the status of the failed sensor start (then in Fault).
     */
    Status start(ApplicationConfig config);

    /**
     * @brief One processing step, in Running or Degraded only (nothing
     * otherwise).
     *
     * Collects the samples; publishes one detection record per complete window
     * (features, reference detector, results); then enters Fault if the sensor
     * is silent (acquisition stopped), else follows the transport: Running to
     * Degraded when it is no longer connected, Degraded to Running when it is
     * again.
     */
    void step();

    /**
     * @brief Recovery command: from Fault only, back to Initializing, then the
     * start-up sequence again with the configuration of start().
     * @retval InvalidArgument Not in Fault; nothing changed.
     * @return Otherwise, as start().
     */
    Status recover();

    /// @return Current operating state.
    [[nodiscard]] OperatingState state() const;

    /// @return Cause of the last state change.
    [[nodiscard]] StateEvent last_event() const;

    /// @return Number of state changes since construction; saturates.
    [[nodiscard]] std::uint32_t state_changes() const;

    /// @return Windows analysed by the detector since construction; saturates.
    [[nodiscard]] std::uint32_t windows_processed() const;

  private:
    // Declaration order is construction order: log_ before state_machine_, which keeps it.
    Acquisition acquisition_;      ///< Sensor, ring buffer and windows.
    ReferenceDetector detector_{}; ///< Configured with the threshold at start().
    Results results_;              ///< Builds and publishes the detection records.
    ModuleLog log_;                ///< Log of the app module, for the state machine.
    StateMachine state_machine_;   ///< Operating state; every change goes through it.
    Transport& transport_;         ///< Watched for the link (connected()).
    ApplicationConfig config_{};   ///< Last configuration given to start(), for recover().
    std::uint32_t windows_processed_count_{}; ///< Windows analysed and published; saturates.
    /// Window buffer, sized for the longest window: lives with the object, not on a thread stack.
    std::array<Sample, kMaxWindowLength> window_;
};

} // namespace ef::core

#endif /* CORE_APPLICATION_HPP */

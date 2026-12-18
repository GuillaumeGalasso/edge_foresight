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
 * @relation(SW-APP-007, scope=file)
 * @relation(SW-HLTH-003, scope=file)
 */

#ifndef CORE_APPLICATION_HPP
#define CORE_APPLICATION_HPP

#include <array>
#include <cstdint>

#include "core/acquisition.hpp"
#include "core/acquisition_types.hpp"
#include "core/core_status.hpp"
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
 * Passive: no thread here, the callers set the pace. Two threads share the
 * work: the acquisition thread calls acquire(), the processing thread calls
 * process(), and each touches only its own side (one thread may also call
 * both in turn); they meet in the ring buffer of the acquisition (single producer,
 * single consumer), in the state of the sensor (atomic), and in a stop request
 * (atomic, from process() to acquire()). Any other thread (health, shell) may
 * call status() or the accessors: they only read counters and the state, each
 * written by one thread at a time and readable from any (atomic). The shell
 * may also ask for a recovery (request_recovery()): the acquisition thread runs
 * it, and publishes that it did (recovery_requests_handled()). The application
 * does not know the health component nor the shell: the composition root gives
 * them status(). The log, the clock and the transport are ready before
 * construction (composition root); the transport may be called from several
 * threads. Not copyable; the ports must outlive it.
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
     * @brief Runs the start-up sequence, before the threads run: starts the sensor (acquisition),
     * then configures the detector, then enters Running, or Degraded when the transport is not
     * connected.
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
     * @brief Acquisition side, for the acquisition thread: the only caller of the
     * sensor once the threads run.
     *
     * First applies a stop requested by process() (the acquisition is stopped,
     * the sensor with it); then a recovery requested by request_recovery(): it
     * runs recover() and counts the request as handled, whatever the result;
     * otherwise collects the samples when the acquisition runs (a read failure
     * is counted by the acquisition). Nothing else: no window, no other state
     * change. Never blocks.
     */
    void acquire();

    /**
     * @brief Processing side, for the processing thread: the only caller of the
     * state machine, the windows, the detector and the results once the threads
     * run. In Running or Degraded only (nothing otherwise).
     *
     * Publishes one detection record per complete window (features, reference
     * detector, results); then, if the sensor is silent, enters Fault and
     * requests the stop of the acquisition from acquire(); else follows the
     * transport: Running to Degraded when it is no longer connected, Degraded to
     * Running when it is again. Never calls the sensor.
     */
    void process();

    /**
     * @brief Recovery command: from Fault only, back to Initializing, then the
     * start-up sequence again with the configuration of start(). Like start(),
     * called while the acquisition side is idle: before the threads run, on a
     * single thread, or by acquire() on a request (request_recovery()). Once the
     * threads run, other threads use request_recovery(), never recover().
     * @retval InvalidArgument Not in Fault; nothing changed.
     * @return Otherwise, as start().
     */
    Status recover();

    /**
     * @brief Asks for a recovery, from any thread (the diagnostic shell): the
     * acquisition thread, owner of the sensor, runs recover() at its next
     * acquire(). In Fault, the processing side no longer changes the state, so
     * the state has one writer at a time. Never blocks; two requests before the
     * next acquire() are handled as one.
     */
    void request_recovery();

    /**
     * @brief Number of recovery requests handled by acquire() since
     * construction, whatever their result; wraps. Any thread: the caller of
     * request_recovery() waits for it to change, then reads the state; the
     * state written by the recovery is visible once the change is seen.
     * @return Requests handled.
     */
    [[nodiscard]] std::uint32_t recovery_requests_handled() const;

    /**
     * @brief Status of the core: its counters and its state, for whoever
     * observes it (the health thread, the diagnostic shell). Reads only;
     * never blocks; may be called from any thread at any time, also before
     * start() and in Fault.
     * @return Counters and state, each read whole; not a snapshot of one instant.
     */
    [[nodiscard]] CoreStatus status() const;

    // The accessors below may be called from any thread.

    /// @return Current operating state.
    [[nodiscard]] OperatingState state() const;

    /// @return Cause of the last state change.
    [[nodiscard]] StateEvent last_event() const;

    /// @return Number of state changes since construction; saturates.
    [[nodiscard]] std::uint32_t state_changes() const;

    /// @return Windows analysed by the detector since construction; saturates.
    [[nodiscard]] std::uint32_t windows_processed() const;

    /// @return Windows skipped because their features or their detection failed; saturates.
    [[nodiscard]] std::uint32_t detection_errors() const;

  private:
    // Declaration order is construction order: log_ before state_machine_, which keeps it.
    Acquisition acquisition_;      ///< Sensor, ring buffer and windows.
    ReferenceDetector detector_{}; ///< Configured with the threshold at start().
    Results results_;              ///< Builds and publishes the detection records.
    ModuleLog log_;                ///< Log of the app module, for the state machine.
    StateMachine state_machine_;   ///< Operating state; every change goes through it.
    Transport& transport_;         ///< Watched for the link (connected()).
    ApplicationConfig config_{};   ///< Last configuration given to start(), for recover().
    std::atomic<std::uint32_t> windows_processed_count_{0}; ///< Windows analysed and published.
    std::atomic<std::uint32_t> detection_errors_count_{0};  ///< Windows skipped on a failure.
    /// Window buffer, sized for the longest window: lives with the object, not on a thread stack.
    std::array<Sample, kMaxWindowLength> window_;
    std::atomic<bool> acquisition_stop_requested_{
        false}; ///< Raised by process(), taken by acquire().
    std::atomic<bool> recover_requested_{
        false}; ///< Raised by request_recovery(), taken by acquire().
    /// Requests handled by acquire(): a signal, not a statistic. Wraps (the waiter looks for a
    /// change); written with release, so the state written by the recovery is visible first.
    std::atomic<std::uint32_t> recover_handled_count_{0};
};

} // namespace ef::core

#endif /* CORE_APPLICATION_HPP */

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file state_machine.hpp
 * @brief Operating states of the device and the events that change them.
 *
 * @relation(SW-APP-002, scope=file)
 * @relation(SW-APP-006, scope=file)
 */

#ifndef CORE_STATE_MACHINE_HPP
#define CORE_STATE_MACHINE_HPP

#include <atomic>
#include <cstdint>

#include "core/module_log.hpp"
#include "ports/operating_state.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/// Events that may change the operating state; the last one is kept as the cause.
enum class StateEvent : std::uint8_t
{
    PowerOn,              ///< Initial cause, before any change; never handled.
    StartupSucceeded,     ///< Sensor started and detector configured.
    SensorStartFailed,    ///< The sensor port did not start.
    InvalidConfiguration, ///< The acquisition or detector configuration was refused.
    SensorSilent,         ///< No sample for longer than the silence time-out.
    LinkLost,             ///< The upper application layer is no longer reachable.
    LinkRestored,         ///< The upper application layer is reachable again.
    RecoveryCommand       ///< Recovery requested (diagnostics).
};

/**
 * @brief Operating state machine (architecture §6.1), without the inference
 * events.
 *
 * Transitions:
 *
 * | From         | Event                                     | To           |
 * |--------------|-------------------------------------------|--------------|
 * | Initializing | StartupSucceeded                          | Running      |
 * | Initializing | SensorStartFailed, InvalidConfiguration   | Fault        |
 * | Running      | LinkLost                                  | Degraded     |
 * | Degraded     | LinkRestored                              | Running      |
 * | Running      | SensorSilent                              | Fault        |
 * | Degraded     | SensorSilent                              | Fault        |
 * | Fault        | RecoveryCommand                           | Initializing |
 *
 * Any other event leaves the state unchanged. Each change is logged with the
 * previous state, the new state and the cause: error into Fault, warning into
 * Degraded, info otherwise. Not copyable; the module log must outlive it.
 */
class StateMachine
{
  public:
    /// @param log Log of the module that owns the state machine.
    explicit StateMachine(ModuleLog& log);

    StateMachine(const StateMachine&) = delete;
    StateMachine& operator=(const StateMachine&) = delete;

    /**
     * @brief Applies @p event.
     * @retval Ok The state changed: logged, counted, cause kept.
     * @retval InvalidArgument The event has no transition from the current state; nothing changed,
     * nothing logged.
     */
    Status handle(StateEvent event);

    /// @return Current operating state; Initializing at construction. May be called from
    /// another thread than handle().
    [[nodiscard]] OperatingState state() const;

    /// @return Event of the last change; PowerOn before any change. May be called from another
    /// thread than handle().
    [[nodiscard]] StateEvent last_event() const;

    /// @return Number of state changes since construction; saturates at its maximum. May be
    /// called from another thread than handle().
    [[nodiscard]] std::uint32_t state_changes() const;

  private:
    // Written by handle() only, from one thread at a time (the processing thread, or the
    // acquisition thread during a recovery in Fault), readable from any thread: atomic, relaxed.
    std::atomic<ef::OperatingState> state_{ef::OperatingState::Initializing};
    std::atomic<ef::core::StateEvent> last_event_{ef::core::StateEvent::PowerOn};
    std::atomic<std::uint32_t> state_changes_count_{0};
    ModuleLog& log_;
};

/// @return Name of @p state in the log ("Initializing", "Running", "Degraded", "Fault").
[[nodiscard]] const char* state_name(OperatingState state);

/// @return Name of @p event in the log ("power on", "startup succeeded", "sensor start failed",
/// "invalid configuration", "sensor silent", "link lost", "link restored", "recovery command").
[[nodiscard]] const char* event_name(StateEvent event);

} // namespace ef::core

#endif /* CORE_STATE_MACHINE_HPP */

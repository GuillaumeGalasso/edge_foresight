/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file state_machine.cpp
 * @brief Operating state machine.
 */

#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>

#include "core/saturating.hpp"
#include "core/state_machine.hpp"

namespace
{

/// One row of the transition table: @p event in state @p from leads to state @p to.
struct Transition
{
    ef::OperatingState from;    ///< State the event is accepted in.
    ef::OperatingState to;      ///< State after the event.
    ef::core::StateEvent event; ///< Event that triggers the change.
};

/// Transition table, as in the architecture (operating states); any other pair is refused.

constexpr auto kTransitions = std::to_array<Transition>({
    {ef::OperatingState::Initializing, ef::OperatingState::Running,
     ef::core::StateEvent::StartupSucceeded},
    {ef::OperatingState::Initializing, ef::OperatingState::Fault,
     ef::core::StateEvent::SensorStartFailed},
    {ef::OperatingState::Initializing, ef::OperatingState::Fault,
     ef::core::StateEvent::InvalidConfiguration},
    {ef::OperatingState::Running, ef::OperatingState::Degraded, ef::core::StateEvent::LinkLost},
    {ef::OperatingState::Degraded, ef::OperatingState::Running, ef::core::StateEvent::LinkRestored},
    {ef::OperatingState::Running, ef::OperatingState::Fault, ef::core::StateEvent::SensorSilent},
    {ef::OperatingState::Degraded, ef::OperatingState::Fault, ef::core::StateEvent::SensorSilent},
    {ef::OperatingState::Fault, ef::OperatingState::Initializing,
     ef::core::StateEvent::RecoveryCommand},
});

/// Log message: longest state names twice, longest event name and separators, with margin.
constexpr std::size_t kLogMessageSize = 64;

} // namespace

namespace ef::core
{

StateMachine::StateMachine(ModuleLog& log) : log_(log) {}

/// @relation(SW-APP-002, scope=function)
/// @relation(SW-APP-006, scope=function)
Status StateMachine::handle(StateEvent event)
{
    Status status = Status::InvalidArgument;
    // Only handle() writes the state: this thread reads its own last value.
    const OperatingState current = state_.load(std::memory_order_relaxed);

    // Getting the next state if it exists
    const auto next_state =
        std::ranges::find_if(kTransitions, [&](const Transition& item)
                             { return ((item.event == event) && (item.from == current)); });

    if (next_state != kTransitions.end())
    {
        // Transition found

        // Build the log message; snprintf truncates and always ends it with '\0'
        char buffer[kLogMessageSize]{};
        const int written =
            std::snprintf(buffer, sizeof(buffer), "%s -> %s: %s", state_name(current),
                          state_name(next_state->to), event_name(next_state->event));

        if (written > 0)
        {
            // Get a string view from the string buffer
            const std::string_view message{buffer};
            // Severity from the new state; no default, the compiler reports a missing state
            switch (next_state->to)
            {
                case OperatingState::Degraded:
                    // warning severity
                    log_.warning(message);
                    break;
                case OperatingState::Fault:
                    // error severity
                    log_.error(message);
                    break;
                case OperatingState::Initializing:
                case OperatingState::Running:
                    // info severity
                    log_.info(message);
                    break;
            }
        }
        state_.store(next_state->to, std::memory_order_relaxed);
        last_event_.store(next_state->event, std::memory_order_relaxed);

        saturating_increment(state_changes_count_);

        status = Status::Ok;
    }

    return status;
}

OperatingState StateMachine::state() const
{
    return state_.load(std::memory_order_relaxed);
}

StateEvent StateMachine::last_event() const
{
    return last_event_.load(std::memory_order_relaxed);
}

std::uint32_t StateMachine::state_changes() const
{
    return state_changes_count_.load(std::memory_order_relaxed);
}

/// @relation(SW-APP-006, scope=function)
const char* state_name(OperatingState state)
{
    const char* name = "unknown";

    // No default: the compiler reports any value left unhandled.
    switch (state)
    {
        case OperatingState::Degraded:
            name = "Degraded";
            break;
        case OperatingState::Fault:
            name = "Fault";
            break;
        case OperatingState::Initializing:
            name = "Initializing";
            break;
        case OperatingState::Running:
            name = "Running";
            break;
    }

    return name;
}

/// @relation(SW-APP-006, scope=function)
const char* event_name(StateEvent event)
{
    const char* name = "unknown";

    // No default: the compiler reports any value left unhandled.
    switch (event)
    {
        case StateEvent::InvalidConfiguration:
            name = "invalid configuration";
            break;
        case StateEvent::LinkLost:
            name = "link lost";
            break;
        case StateEvent::LinkRestored:
            name = "link restored";
            break;
        case StateEvent::PowerOn:
            name = "power on";
            break;
        case StateEvent::RecoveryCommand:
            name = "recovery command";
            break;
        case StateEvent::SensorSilent:
            name = "sensor silent";
            break;
        case StateEvent::SensorStartFailed:
            name = "sensor start failed";
            break;
        case StateEvent::StartupSucceeded:
            name = "startup succeeded";
            break;
    }

    return name;
}

} // namespace ef::core

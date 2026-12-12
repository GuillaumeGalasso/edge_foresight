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
#include <limits>
#include <string_view>

#include "core/state_machine.hpp"
#include "ports/health.hpp"

// TODO: ton code (ticket 11, step 3). These bodies only make the tests build.

namespace
{

struct Transition
{
    ef::OperatingState from;
    ef::OperatingState to;
    ef::core::StateEvent event;
};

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

constexpr std::size_t kLogMessageSize = 64;

} // namespace

namespace ef::core
{

StateMachine::StateMachine(ModuleLog& log) : log_(log) {}

Status StateMachine::handle(StateEvent event)
{
    Status status = Status::InvalidArgument;

    // Getting the next state if it exists
    const auto next_state =
        std::ranges::find_if(kTransitions, [&](const Transition& item)
                             { return ((item.event == event) && (item.from == state_)); });

    if (next_state != kTransitions.end())
    {
        // Transition found

        // Build the log string
        char buffer[kLogMessageSize]{};
        const int written =
            std::snprintf(buffer, sizeof(buffer), "%s -> %s: %s", state_name(state_),
                          state_name(next_state->to), event_name(next_state->event));

        if (written > 0)
        {
            // Get a string view from the string buffer
            const std::string_view message{buffer};
            // Log it with the right severity
            switch (next_state->to)
            {
                case OperatingState::Degraded:
                    // warning severity
                    log_.warning(buffer);
                    break;
                case OperatingState::Fault:
                    // error severity
                    log_.error(buffer);
                    break;
                case OperatingState::Initializing:
                case OperatingState::Running:
                    // info severity
                    log_.info(buffer);
                    break;
            }
        }
        state_ = next_state->to;
        last_event_ = next_state->event;

        if (state_changes_count_ < std::numeric_limits<std::uint32_t>::max())
        {
            state_changes_count_++;
        }

        status = Status::Ok;
    }

    return status;
}

OperatingState StateMachine::state() const
{
    return state_;
}

StateEvent StateMachine::last_event() const
{
    return last_event_;
}

std::uint32_t StateMachine::state_changes() const
{
    return state_changes_count_;
}

const char* state_name(OperatingState state)
{
    switch (state)
    {
        case OperatingState::Degraded:
            return "Degraded";
        case OperatingState::Fault:
            return "Fault";
        case OperatingState::Initializing:
            return "Initializing";
        case OperatingState::Running:
            return "Running";
    }
    return "unknown";
}

const char* event_name(StateEvent event)
{
    switch (event)
    {
        case StateEvent::InvalidConfiguration:
            return "invalid configuration";
        case StateEvent::LinkLost:
            return "link lost";
        case StateEvent::LinkRestored:
            return "link restored";
        case StateEvent::PowerOn:
            return "power on";
        case StateEvent::RecoveryCommand:
            return "recovery command";
        case StateEvent::SensorSilent:
            return "sensor silent";
        case StateEvent::SensorStartFailed:
            return "sensor start failed";
        case StateEvent::StartupSucceeded:
            return "startup succeeded";
    }
    return "unknown";
}

} // namespace ef::core

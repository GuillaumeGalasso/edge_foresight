/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file state_machine.cpp
 * @brief Operating state machine.
 */

#include "core/state_machine.hpp"

// TODO: ton code (ticket 11, step 3). These bodies only make the tests build.

namespace ef::core
{

StateMachine::StateMachine(ModuleLog& log) {}

Status StateMachine::handle(StateEvent event)
{
    return Status::NotSupported;
}

OperatingState StateMachine::state() const
{
    return OperatingState::Fault;
}

StateEvent StateMachine::last_event() const
{
    return StateEvent::RecoveryCommand;
}

std::uint32_t StateMachine::state_changes() const
{
    return 0;
}

const char* state_name(OperatingState state)
{
    return "";
}

const char* event_name(StateEvent event)
{
    return "";
}

} // namespace ef::core

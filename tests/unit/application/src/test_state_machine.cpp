/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_state_machine.cpp
 * @brief Unit tests of the state machine: every transition of the table,
 *        refused events, cause, counter, log.
 */

#include <array>
#include <cstddef>
#include <string_view>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/module_log.hpp"
#include "core/state_machine.hpp"
#include "fakes/fake_log.hpp"
#include "ports/log.hpp"
#include "ports/operating_state.hpp"
#include "ports/status.hpp"

using ef::OperatingState;
using ef::Severity;
using ef::Status;
using ef::core::event_name;
using ef::core::LogModule;
using ef::core::ModuleLog;
using ef::core::state_name;
using ef::core::StateEvent;
using ef::core::StateMachine;
using ef::test::FakeLog;

// Holds a reference to the module log: not copyable.
static_assert(!std::is_copy_constructible_v<StateMachine>);
static_assert(!std::is_copy_assignable_v<StateMachine>);

namespace
{

FakeLog fake_log;
ModuleLog app_log{fake_log, LogModule::App};

/// Every event, to try each one from each state.
constexpr std::array<StateEvent, 8> kEvents{
    StateEvent::PowerOn,           StateEvent::StartupSucceeded,
    StateEvent::SensorStartFailed, StateEvent::InvalidConfiguration,
    StateEvent::SensorSilent,      StateEvent::LinkLost,
    StateEvent::LinkRestored,      StateEvent::RecoveryCommand};

/// Brings a new state machine to @p target through allowed events only.
void reach(StateMachine& machine, OperatingState target)
{
    switch (target)
    {
        case OperatingState::Initializing:
            break;
        case OperatingState::Running:
            (void)machine.handle(StateEvent::StartupSucceeded);
            break;
        case OperatingState::Degraded:
            (void)machine.handle(StateEvent::StartupSucceeded);
            (void)machine.handle(StateEvent::LinkLost);
            break;
        case OperatingState::Fault:
            (void)machine.handle(StateEvent::SensorStartFailed);
            break;
    }
}

/// Expected state after @p event from @p from; @p from itself when the event is refused.
OperatingState expected(OperatingState from, StateEvent event)
{
    OperatingState to = from;
    if ((from == OperatingState::Initializing) && (event == StateEvent::StartupSucceeded))
    {
        to = OperatingState::Running;
    }
    else if ((from == OperatingState::Initializing) &&
             ((event == StateEvent::SensorStartFailed) ||
              (event == StateEvent::InvalidConfiguration)))
    {
        to = OperatingState::Fault;
    }
    else if ((from == OperatingState::Running) && (event == StateEvent::LinkLost))
    {
        to = OperatingState::Degraded;
    }
    else if ((from == OperatingState::Degraded) && (event == StateEvent::LinkRestored))
    {
        to = OperatingState::Running;
    }
    else if (((from == OperatingState::Running) || (from == OperatingState::Degraded)) &&
             (event == StateEvent::SensorSilent))
    {
        to = OperatingState::Fault;
    }
    else if ((from == OperatingState::Fault) && (event == StateEvent::RecoveryCommand))
    {
        to = OperatingState::Initializing;
    }
    return to;
}

void reset(void* /*fixture*/)
{
    fake_log.clear();
}

} // namespace

ZTEST_SUITE(state_machine, nullptr, nullptr, reset, nullptr, nullptr);

/// @relation(SW-APP-002, scope=function)
ZTEST(state_machine, test_starts_in_initializing_with_no_change)
{
    const StateMachine machine{app_log};

    zassert_equal(machine.state(), OperatingState::Initializing);
    zassert_equal(machine.last_event(), StateEvent::PowerOn);
    zassert_equal(machine.state_changes(), 0U);
}

/// @relation(SW-APP-002, scope=function)
ZTEST(state_machine, test_every_event_from_every_state_follows_the_table)
{
    constexpr std::array<OperatingState, 4> kStates{
        OperatingState::Initializing, OperatingState::Running, OperatingState::Degraded,
        OperatingState::Fault};
    for (const OperatingState from : kStates)
    {
        for (const StateEvent event : kEvents)
        {
            StateMachine machine{app_log};
            reach(machine, from);
            zassert_equal(machine.state(), from, "could not reach %s", state_name(from));
            const OperatingState to = expected(from, event);

            const Status status = machine.handle(event);

            zassert_equal(machine.state(), to, "%s + %s", state_name(from), event_name(event));
            zassert_equal(status, (to != from) ? Status::Ok : Status::InvalidArgument,
                          "%s + %s: wrong status", state_name(from), event_name(event));
        }
    }
}

/// @relation(SW-APP-002, scope=function)
ZTEST(state_machine, test_refused_event_changes_nothing)
{
    StateMachine machine{app_log};
    reach(machine, OperatingState::Running);
    fake_log.clear();

    zassert_equal(machine.handle(StateEvent::RecoveryCommand), Status::InvalidArgument);

    zassert_equal(machine.state(), OperatingState::Running);
    zassert_equal(machine.last_event(), StateEvent::StartupSucceeded, "cause overwritten");
    zassert_equal(machine.state_changes(), 1U, "a refused event was counted");
    zassert_equal(fake_log.total(), 0U, "a refused event was logged");
}

/// @relation(SW-APP-006, scope=function)
ZTEST(state_machine, test_changes_are_counted_and_keep_their_cause)
{
    StateMachine machine{app_log};

    zassert_equal(machine.handle(StateEvent::StartupSucceeded), Status::Ok);
    zassert_equal(machine.handle(StateEvent::SensorSilent), Status::Ok);
    zassert_equal(machine.handle(StateEvent::RecoveryCommand), Status::Ok);

    zassert_equal(machine.state(), OperatingState::Initializing);
    zassert_equal(machine.last_event(), StateEvent::RecoveryCommand);
    zassert_equal(machine.state_changes(), 3U);
}

/// @relation(SW-APP-006, scope=function)
ZTEST(state_machine, test_change_is_logged_with_both_states_and_the_cause)
{
    StateMachine machine{app_log};
    reach(machine, OperatingState::Running);
    fake_log.clear();

    zassert_equal(machine.handle(StateEvent::SensorSilent), Status::Ok);

    zassert_equal(fake_log.total(), 1U);
    zassert_true(fake_log.last_module() == "app");
    const std::string_view message = fake_log.last_message();
    zassert_true(message.find("Running") != std::string_view::npos, "previous state missing");
    zassert_true(message.find("Fault") != std::string_view::npos, "new state missing");
    zassert_true(message.find("sensor silent") != std::string_view::npos, "cause missing");
    zassert_true(message.find("Running") < message.find("Fault"), "states in the wrong order");
}

/// @relation(SW-APP-006, scope=function)
ZTEST(state_machine, test_severity_follows_the_new_state)
{
    StateMachine machine{app_log};

    zassert_equal(machine.handle(StateEvent::StartupSucceeded), Status::Ok);
    zassert_equal(fake_log.last_severity(), Severity::Info, "into Running");

    zassert_equal(machine.handle(StateEvent::LinkLost), Status::Ok);
    zassert_equal(fake_log.last_severity(), Severity::Warning, "into Degraded");

    zassert_equal(machine.handle(StateEvent::SensorSilent), Status::Ok);
    zassert_equal(fake_log.last_severity(), Severity::Error, "into Fault");

    zassert_equal(machine.handle(StateEvent::RecoveryCommand), Status::Ok);
    zassert_equal(fake_log.last_severity(), Severity::Info, "into Initializing");
}

/// @relation(SW-APP-006, scope=function)
ZTEST(state_machine, test_names_of_the_states_and_the_events)
{
    zassert_true(std::string_view{state_name(OperatingState::Initializing)} == "Initializing");
    zassert_true(std::string_view{state_name(OperatingState::Running)} == "Running");
    zassert_true(std::string_view{state_name(OperatingState::Degraded)} == "Degraded");
    zassert_true(std::string_view{state_name(OperatingState::Fault)} == "Fault");

    constexpr std::array<std::string_view, 8> kNames{
        "power on",      "startup succeeded", "sensor start failed", "invalid configuration",
        "sensor silent", "link lost",         "link restored",       "recovery command"};
    for (std::size_t i = 0; i < kEvents.size(); ++i)
    {
        zassert_true(std::string_view{event_name(kEvents[i])} == kNames[i], "event %zu: %s", i,
                     event_name(kEvents[i]));
    }
}

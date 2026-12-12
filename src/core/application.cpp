/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file application.cpp
 * @brief Application: start-up, processing, operating states.
 */

#include "core/application.hpp"

// TODO: ton code (ticket 11, step 4). These bodies only make the tests build.

namespace ef::core
{

Application::Application(Sensor& sensor, const Clock& clock, Log& log, Transport& transport) {}

Status Application::start(ApplicationConfig config)
{
    return Status::NotSupported;
}

void Application::step() {}

Status Application::recover()
{
    return Status::NotSupported;
}

OperatingState Application::state() const
{
    return OperatingState::Fault;
}

StateEvent Application::last_event() const
{
    return StateEvent::PowerOn;
}

std::uint32_t Application::state_changes() const
{
    return 0;
}

std::uint32_t Application::windows_processed() const
{
    return 0;
}

} // namespace ef::core

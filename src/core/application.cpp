/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file application.cpp
 * @brief Application: start-up, processing, operating states.
 */

#include "core/application.hpp"

#include <cstdint>
#include <limits>
#include <span>

#include "core/features.hpp"

namespace ef::core
{

Application::Application(Sensor& sensor, const Clock& clock, Log& log, Transport& transport)
    : acquisition_(sensor, clock, log), results_(transport), log_(log, LogModule::App),
      state_machine_(log_), transport_(transport)
{
}

/// @relation(SW-APP-001, scope=function)
/// @relation(SW-APP-003, scope=function)
Status Application::start(ApplicationConfig config)
{
    Status status = Status::InvalidArgument;

    if (state_machine_.state() == OperatingState::Initializing)
    {
        config_ = config;
        status = acquisition_.start(config_.acquisition);
        if (status == Status::Ok)
        {
            status = detector_.configure(config_.threshold_mg);
            if (status == Status::Ok)
            {
                (void)state_machine_.handle(StateEvent::StartupSucceeded);

                if (!transport_.connected())
                {
                    (void)state_machine_.handle(StateEvent::LinkLost);
                }
            }
            else
            {
                (void)state_machine_.handle(StateEvent::InvalidConfiguration);
                status = Status::InvalidArgument;
                (void)acquisition_.stop();
            }
        }
        else if (status == Status::InvalidArgument)
        {
            (void)state_machine_.handle(StateEvent::InvalidConfiguration);
        }
        else
        {
            (void)state_machine_.handle(StateEvent::SensorStartFailed);
        }
    }

    return status;
}

// TODO: ton code (ticket 12, step 3). These bodies only make the tests build.
/// @relation(SW-APP-007, scope=function)
void Application::acquire()
{
    // Check is acquisition stop is requested
    if (acquisition_stop_requested_.load(std::memory_order_acquire))
    {
        // stop the acquisition
        (void)acquisition_.stop();

        // stop request is reset
        acquisition_stop_requested_.store(false, std::memory_order_release);
    }
    else
    {
        // collect the samples
        (void)acquisition_.collect();
    }
    (void)acquisition_.collect();
}

/// @relation(SW-APP-002, scope=function)
/// @relation(SW-APP-004, scope=function)
/// @relation(SW-APP-007, scope=function)
void Application::process()
{
    if ((state_machine_.state() == OperatingState::Running) ||
        (state_machine_.state() == OperatingState::Degraded))
    {
        // Only the filled part of the buffer: the window has its configured length
        const std::span<Sample> window =
            std::span<Sample>{window_}.first(config_.acquisition.window.length);
        bool window_ready = false;

        // Every complete window: features (RMS), detector (score, decision), publication.
        // A window whose features or detection fail is skipped, the next one is processed.
        do
        {
            WindowInfo window_info{};
            Status status = acquisition_.next_window(window, window_info, window_ready);

            if ((status == Status::Ok) && window_ready)
            {
                FeatureVector window_features{};
                DetectorResult window_result{};

                status = compute_features(window, window_features);
                if (status == Status::Ok)
                {
                    status = detector_.detect(window_features, window_result);
                }

                if (status == Status::Ok)
                {
                    if (windows_processed_count_ < std::numeric_limits<std::uint32_t>::max())
                    {
                        windows_processed_count_++;
                    }
                    results_.publish(window_info, window_result, detector_);
                }
            }
        } while (window_ready);

        // Silent sensor: stop the acquisition, then Fault; the transition is in the table
        if (acquisition_.fault() == SensorFault::Silent)
        {
            acquisition_stop_requested_.store(true, std::memory_order_release);
            (void)state_machine_.handle(StateEvent::SensorSilent);
        }

        // Link to the upper layer: Running <-> Degraded; the state is checked in the condition
        if (!transport_.connected() && state_machine_.state() == OperatingState::Running)
        {
            (void)state_machine_.handle(StateEvent::LinkLost);
        }
        else if (transport_.connected() && state_machine_.state() == OperatingState::Degraded)
        {
            (void)state_machine_.handle(StateEvent::LinkRestored);
        }
    }
}

// TODO (ticket 12, step 3): step() becomes acquire(), process(), then the requested stop.
/// @relation(SW-APP-002, scope=function)
/// @relation(SW-APP-004, scope=function)
void Application::step()
{
    acquire();
    process();

    // If acquisition stop was requested, stop it by calling acquire() once again
    if (acquisition_stop_requested_.load(std::memory_order_acquire))
    {
        acquire();
    }
}

/// @relation(SW-APP-005, scope=function)
Status Application::recover()
{
    Status status = Status::InvalidArgument;

    if (state_machine_.state() == OperatingState::Fault)
    {
        status = state_machine_.handle(StateEvent::RecoveryCommand);
        if (status == Status::Ok)
        {
            status = start(config_);
        }
    }

    return status;
}

OperatingState Application::state() const
{
    return state_machine_.state();
}

StateEvent Application::last_event() const
{
    return state_machine_.last_event();
}

std::uint32_t Application::state_changes() const
{
    return state_machine_.state_changes();
}

std::uint32_t Application::windows_processed() const
{
    return windows_processed_count_;
}

} // namespace ef::core

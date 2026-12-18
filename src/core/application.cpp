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
#include <span>

#include "core/features.hpp"
#include "core/saturating.hpp"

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

/// @relation(SW-APP-007, scope=function)
void Application::acquire()
{
    // Each request is read and reset in one operation: it cannot be lost between the two.
    // Acquire: what the requesting thread wrote before its request (process() for the stop, the
    // shell for the recovery) is visible here.
    const bool stop_requested =
        acquisition_stop_requested_.exchange(false, std::memory_order_acquire);
    if (stop_requested)
    {
        (void)acquisition_.stop();
    }

    // After the stop: a recovery starts the sensor again, so a pending stop must not undo it.
    const bool recovery_requested = recover_requested_.exchange(false, std::memory_order_acquire);
    if (recovery_requested)
    {
        (void)recover();
        // Release, unlike the statistics: the waiter reads the state once it sees the change.
        recover_handled_count_.fetch_add(1, std::memory_order_release);
    }

    if (!stop_requested && !recovery_requested && acquisition_.running())
    {
        // A read failure is counted by the acquisition
        (void)acquisition_.collect();
    }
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
                    saturating_increment(windows_processed_count_);
                    results_.publish(window_info, window_result, detector_);
                }
                else
                {
                    saturating_increment(detection_errors_count_);
                }
            }
        } while (window_ready);

        // Silent sensor: Fault, then the stop is requested from acquire(), as the last action on
        // the acquisition (release: publishes what this thread did before)
        if (acquisition_.fault() == SensorFault::Silent)
        {
            (void)state_machine_.handle(StateEvent::SensorSilent);
            acquisition_stop_requested_.store(true, std::memory_order_release);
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

/// @relation(SW-DIAG-003, scope=function)
void Application::request_recovery()
{
    recover_requested_.store(true, std::memory_order_release);
}

std::uint32_t Application::recovery_requests_handled() const
{
    return recover_handled_count_.load(std::memory_order_acquire);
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

/// @relation(SW-HLTH-001, scope=function)
CoreStatus Application::status() const
{
    return CoreStatus{
        .acquisition = acquisition_.counters(),
        .windows_processed = windows_processed(),
        .detection_errors = detection_errors(),
        .detections_published = results_.published_count(),
        .model_version = detector_.model_version(),
        .state = state(),
    };
}

std::uint32_t Application::detection_errors() const
{
    return detection_errors_count_.load(std::memory_order_relaxed);
}

std::uint32_t Application::windows_processed() const
{
    return windows_processed_count_.load(std::memory_order_relaxed);
}

} // namespace ef::core

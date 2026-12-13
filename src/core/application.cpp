/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file application.cpp
 * @brief Application: start-up, processing, operating states.
 */
#include <limits>

#include "core/application.hpp"

// TODO: ton code (ticket 11, step 4). These bodies only make the tests build.

namespace ef::core
{

Application::Application(Sensor& sensor, const Clock& clock, Log& log, Transport& transport)
    : acquisition_(sensor, clock, log), results_(transport), log_(log, LogModule::App),
      state_machine_(log_), transport_(transport)
{
}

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

void Application::step()
{
    Status status = Status::InvalidArgument;

    if ((state_machine_.state() == OperatingState::Running) ||
        (state_machine_.state() == OperatingState::Degraded))
    {
        status = acquisition_.collect();
        if (status == Status::Ok)
        {
            const std::span<Sample> adjusted_window =
                std::span<Sample>{window_}.first(config_.acquisition.window.length);
            WindowInfo window_info;
            bool window_ready = false;
            FeatureVector window_features{};
            DetectorResult window_result{};

            // 1. Collect samples
            // 2. Get windows
            // 3. Windows processing (RMS, score, desision)
            // 4. Pusblish decision
            do
            {
                window_ = {0};
                window_info = {0};
                window_ready = false;
                window_features = {0};
                window_result = {
                    .decision = Decision::Anomaly,
                    .score = 0,
                };

                status = acquisition_.next_window(adjusted_window, window_info, window_ready);

                if (window_ready)
                {
                    // window is complete

                    // RMS processing on the received window
                    status = compute_features(adjusted_window, window_features);

                    // Get the associated score and decision
                    if (status == Status::Ok)
                    {
                        status = detector_.detect(window_features, window_result);
                    }

                    // publish the detection status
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
        }

        // Silent sensor handling
        if (acquisition_.fault() == SensorFault::Silent)
        {
            (void)acquisition_.stop();
            (void)state_machine_.handle(StateEvent::SensorSilent);
        }

        // Transport connection handling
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

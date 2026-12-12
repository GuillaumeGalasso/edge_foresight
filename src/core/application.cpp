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

Application::Application(Sensor& sensor, const Clock& clock, Log& log, Transport& transport)
    : acquisition_(sensor, clock, log), results_(transport), log_(log, LogModule::App),
      state_machine_(log_)
{
}

Status Application::start(ApplicationConfig config)
{
    return Status::NotSupported;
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
            std::array<Sample, kMaxWindowLength> window;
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
                status = acquisition_.next_window(window, window_info, window_ready);

                if (window_ready)
                {
                    // window is complete

                    // RMS processing on the received window
                    status = compute_features(window, window_features);

                    // Get the associated score and decision
                    if (status == Status::Ok)
                    {
                        status = detector_.detect(window_features, window_result);
                    }

                    // publish the detection status
                    if (status == Status::Ok)
                    {
                        results_.publish(window_info, window_result, detector_);
                    }
                }
            } while ((status == Status::Ok) && (window_ready));

            // Silent sensor handling

            // Transport connection handling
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

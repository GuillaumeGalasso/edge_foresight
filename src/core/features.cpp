/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file features.cpp
 * @brief Feature vector of a window.
 */

#include <cmath>

#include "acquisition_types.hpp"
#include "core/features.hpp"

// TODO: ton code (ticket 9, step 1). This body only makes the tests build.

namespace ef::core
{

Status compute_features(std::span<const Sample> window, FeatureVector& features)
{
    Status status = Status::InvalidArgument;

    if ((window.size() > 0) && (window.size() <= kMaxWindowLength))
    {
        std::array<std::int64_t, kFeatureCount> sum_x{};
        std::array<std::int64_t, kFeatureCount> sum_x2{};

        for (const Sample sample : window)
        {
            sum_x[kVibrationRmsX] += sample.accel_x_mg;
            sum_x[kVibrationRmsY] += sample.accel_y_mg;
            sum_x[kVibrationRmsZ] += sample.accel_z_mg;

            sum_x2[kVibrationRmsX] += (sample.accel_x_mg * sample.accel_x_mg);
            sum_x2[kVibrationRmsY] += (sample.accel_y_mg * sample.accel_y_mg);
            sum_x2[kVibrationRmsZ] += (sample.accel_z_mg * sample.accel_z_mg);
        }

        const size_t window_length = window.size();

        features.values[kVibrationRmsX] =
            std::sqrt(static_cast<float>((window_length * sum_x2[kVibrationRmsX] -
                                          sum_x[kVibrationRmsX] * sum_x[kVibrationRmsX]))) /
            static_cast<float>(window_length);
        features.values[kVibrationRmsY] =
            std::sqrt(static_cast<float>((window_length * sum_x2[kVibrationRmsY] -
                                          sum_x[kVibrationRmsY] * sum_x[kVibrationRmsY]))) /
            static_cast<float>(window_length);
        features.values[kVibrationRmsZ] =
            std::sqrt(static_cast<float>((window_length * sum_x2[kVibrationRmsZ] -
                                          sum_x[kVibrationRmsZ] * sum_x[kVibrationRmsZ]))) /
            static_cast<float>(window_length);

        status = Status::Ok;
    }

    return status;
}

} // namespace ef::core

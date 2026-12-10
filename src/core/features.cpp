/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file features.cpp
 * @brief Feature vector of a window.
 */

#include "core/features.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/acquisition_types.hpp"

namespace ef::core
{

// The loops below index the feature vector by axis: X, Y, Z in that order.
static_assert((kVibrationRmsX == 0) && (kVibrationRmsY == 1) && (kVibrationRmsZ == 2));

/// @relation(SW-FEAT-001, scope=function)
Status compute_features(std::span<const Sample> window, FeatureVector& features)
{
    Status status = Status::InvalidArgument;

    if ((window.size() > 0) && (window.size() <= kMaxWindowLength))
    {
        // Exact integer sums: with N <= 2048 and |x| <= 2^15, every term of
        // N * sum(x^2) - sum(x)^2 stays below 2^53.
        std::array<std::int64_t, kFeatureCount> sum_x{};
        std::array<std::int64_t, kFeatureCount> sum_x2{};

        for (const Sample& sample : window)
        {
            // Same order as the feature vector: kVibrationRmsX, Y, Z.
            const std::array<std::int64_t, kFeatureCount> accel_mg{
                sample.accel_x_mg, sample.accel_y_mg, sample.accel_z_mg};

            for (std::size_t axis = 0; axis < kFeatureCount; ++axis)
            {
                sum_x[axis] += accel_mg[axis];
                sum_x2[axis] += accel_mg[axis] * accel_mg[axis];
            }
        }

        // RMS around the mean: sqrt(N * sum(x^2) - sum(x)^2) / N, single precision.
        const auto window_length = static_cast<std::int64_t>(window.size());

        for (std::size_t axis = 0; axis < kFeatureCount; ++axis)
        {
            const std::int64_t numerator =
                (window_length * sum_x2[axis]) - (sum_x[axis] * sum_x[axis]);
            features.values[axis] =
                std::sqrt(static_cast<float>(numerator)) / static_cast<float>(window_length);
        }

        status = Status::Ok;
    }

    return status;
}

} // namespace ef::core

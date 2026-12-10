/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_features.cpp
 * @brief Unit tests of the placeholder features: vibration RMS per axis,
 *        static part removed, exact over the largest window.
 */

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/features.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using ef::Sample;
using ef::Status;
using ef::core::compute_features;
using ef::core::FeatureVector;
using ef::core::kFeatureCount;
using ef::core::kMaxWindowLength;
using ef::core::kVibrationRmsX;
using ef::core::kVibrationRmsY;
using ef::core::kVibrationRmsZ;

namespace
{

/// One more than the largest window; too large for a test stack.
std::array<Sample, kMaxWindowLength + 1U> samples;

/// Fills samples[0..count) with x, y, z alternating between +amplitude and
/// -amplitude around their offset; returns that part.
std::span<const Sample> square_wave(std::size_t count, std::int16_t offset_mg,
                                    std::int16_t amplitude_x_mg, std::int16_t amplitude_y_mg,
                                    std::int16_t amplitude_z_mg)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const int sign = ((i % 2U) == 0U) ? 1 : -1;
        samples[i] =
            Sample{.seq_num = static_cast<std::uint32_t>(i),
                   .accel_x_mg = static_cast<std::int16_t>(offset_mg + sign * amplitude_x_mg),
                   .accel_y_mg = static_cast<std::int16_t>(offset_mg + sign * amplitude_y_mg),
                   .accel_z_mg = static_cast<std::int16_t>(offset_mg + sign * amplitude_z_mg)};
    }
    return {samples.data(), count};
}

/// True when @p value is within @p relative of @p expected.
bool near(float value, float expected, float relative)
{
    return std::fabs(value - expected) <= (relative * std::fabs(expected));
}

} // namespace

ZTEST_SUITE(features, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_the_vector_holds_one_rms_per_axis)
{
    zassert_equal(kFeatureCount, 3U);
    zassert_true((kVibrationRmsX != kVibrationRmsY) && (kVibrationRmsY != kVibrationRmsZ) &&
                 (kVibrationRmsX != kVibrationRmsZ));
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_rms_of_a_square_wave_is_its_amplitude)
{
    FeatureVector features{};

    zassert_equal(compute_features(square_wave(8, 0, 100, 200, 300), features), Status::Ok);

    zassert_equal(features.values[kVibrationRmsX], 100.0F);
    zassert_equal(features.values[kVibrationRmsY], 200.0F);
    zassert_equal(features.values[kVibrationRmsZ], 300.0F);
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_static_acceleration_does_not_count)
{
    FeatureVector features{};

    // Gravity on every axis, no vibration.
    zassert_equal(compute_features(square_wave(8, 1'000, 0, 0, 0), features), Status::Ok);

    zassert_equal(features.values[kVibrationRmsX], 0.0F, "the static part was counted");
    zassert_equal(features.values[kVibrationRmsY], 0.0F);
    zassert_equal(features.values[kVibrationRmsZ], 0.0F);
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_offset_does_not_change_the_vibration_rms)
{
    FeatureVector features{};

    zassert_equal(compute_features(square_wave(8, -1'000, 100, 200, 300), features), Status::Ok);

    zassert_equal(features.values[kVibrationRmsX], 100.0F);
    zassert_equal(features.values[kVibrationRmsY], 200.0F);
    zassert_equal(features.values[kVibrationRmsZ], 300.0F);
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_one_sample_has_no_vibration)
{
    FeatureVector features{};

    zassert_equal(compute_features(square_wave(1, 500, 100, 100, 100), features), Status::Ok);

    zassert_equal(features.values[kVibrationRmsX], 0.0F);
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_uneven_signal_gives_the_rms_around_the_mean)
{
    // x: 0, 0, 0, 4 -> mean 1, deviations -1, -1, -1, 3 -> RMS sqrt(12 / 4) = sqrt(3).
    for (std::size_t i = 0; i < 4U; ++i)
    {
        samples[i] = Sample{.seq_num = static_cast<std::uint32_t>(i),
                            .accel_x_mg = static_cast<std::int16_t>((i == 3U) ? 4 : 0),
                            .accel_y_mg = 0,
                            .accel_z_mg = 0};
    }
    FeatureVector features{};

    zassert_equal(compute_features(std::span<const Sample>{samples.data(), 4}, features),
                  Status::Ok);

    zassert_true(near(features.values[kVibrationRmsX], std::sqrt(3.0F), 1e-6F), "rms %f",
                 static_cast<double>(features.values[kVibrationRmsX]));
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_largest_window_at_full_scale_does_not_overflow)
{
    FeatureVector features{};

    // 2048 samples between -32767 and +32767: sums of squares far beyond 32 bits.
    zassert_equal(
        compute_features(square_wave(kMaxWindowLength, 0, 32'767, 32'767, 32'767), features),
        Status::Ok);

    zassert_true(near(features.values[kVibrationRmsX], 32'767.0F, 1e-5F), "rms %f",
                 static_cast<double>(features.values[kVibrationRmsX]));
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_empty_window_is_refused_and_the_vector_untouched)
{
    FeatureVector features{.values = {7.0F, 7.0F, 7.0F}};

    zassert_equal(compute_features(std::span<const Sample>{}, features), Status::InvalidArgument);

    zassert_equal(features.values[kVibrationRmsX], 7.0F, "vector changed on error");
}

/// @relation(SW-FEAT-001, scope=function)
ZTEST(features, test_window_longer_than_the_largest_is_refused)
{
    FeatureVector features{.values = {7.0F, 7.0F, 7.0F}};

    zassert_equal(compute_features(square_wave(kMaxWindowLength + 1U, 0, 1, 1, 1), features),
                  Status::InvalidArgument);

    zassert_equal(features.values[kVibrationRmsX], 7.0F, "vector changed on error");
}

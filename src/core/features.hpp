/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file features.hpp
 * @brief Feature vector of a window: placeholder feature set, vibration RMS
 * per axis.
 *
 * @relation(SW-FEAT-001, scope=file)
 */

#ifndef CORE_FEATURES_HPP
#define CORE_FEATURES_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/// Version of the feature set: changes whenever a feature is added, removed or computed
/// differently. 0: placeholder set, until the feature set of the ML design.
inline constexpr std::uint16_t kFeatureSetVersion = 0;

/// Number of features in the vector.
inline constexpr std::size_t kFeatureCount = 3;

/// Position of each feature in the vector.
inline constexpr std::size_t kVibrationRmsX = 0; ///< RMS of the vibration on X, in mg.
inline constexpr std::size_t kVibrationRmsY = 1; ///< RMS of the vibration on Y, in mg.
inline constexpr std::size_t kVibrationRmsZ = 2; ///< RMS of the vibration on Z, in mg.

/// Feature vector of one window.
struct FeatureVector
{
    std::array<float, kFeatureCount> values; ///< Indexed by kVibrationRmsX… .
};

/**
 * @brief Computes the feature vector of a window.
 *
 * Vibration RMS per axis: the RMS of the acceleration around its mean over the
 * window, so that the static part (gravity, sensor offset) does not count.
 *
 * @param window Samples of the window, 1 to kMaxWindowLength.
 * @param features Feature vector of the window; untouched on error.
 * @retval Ok Computed.
 * @retval InvalidArgument Empty window, or longer than kMaxWindowLength.
 */
Status compute_features(std::span<const Sample> window, FeatureVector& features);

} // namespace ef::core

#endif /* CORE_FEATURES_HPP */

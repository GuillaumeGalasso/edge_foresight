/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file reference_detector.hpp
 * @brief Reference detector: deterministic threshold on the vibration RMS, for
 * integration tests.
 *
 * @relation(SW-DET-002, scope=file)
 */

#ifndef CORE_REFERENCE_DETECTOR_HPP
#define CORE_REFERENCE_DETECTOR_HPP

#include "core/detector.hpp"
#include "core/features.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/**
 * @brief Threshold detector: score = highest vibration RMS of the three axes
 * divided by the threshold; anomaly when the score is 1 or more.
 *
 * Deterministic: the same feature vector always gives the same result. Not
 * configured until configure() succeeds.
 */
class ReferenceDetector final : public Detector
{
  public:
    ReferenceDetector() = default;

    /**
     * @brief Sets the threshold.
     * @param threshold_mg Vibration RMS from which a window is an anomaly, in mg.
     * @retval Ok Configured.
     * @retval InvalidArgument Threshold not a finite number above 0; configuration unchanged.
     */
    Status configure(float threshold_mg);

    /// @copydoc Detector::detect
    Status detect(const FeatureVector& features, DetectorResult& result) override;

    /// @return DetectorType::Reference.
    [[nodiscard]] DetectorType type() const override;

    /// @return {0, 0, 0}: no model.
    [[nodiscard]] ModelVersion model_version() const override;

  private:
    float threshold_mg_{};             ///< Last threshold accepted, in mg.
    bool threshold_configured_{false}; ///< True once configure() succeeded.
};

} // namespace ef::core

#endif /* CORE_REFERENCE_DETECTOR_HPP */

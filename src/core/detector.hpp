/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file detector.hpp
 * @brief Common interface of the detectors: a feature vector in, a decision
 * and an anomaly score out.
 *
 * @relation(SW-DET-001, scope=file)
 */

#ifndef CORE_DETECTOR_HPP
#define CORE_DETECTOR_HPP

#include "core/features.hpp"
#include "ports/detection.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/// Output of a detector for one window.
struct DetectorResult
{
    Decision decision; ///< Verdict on the window.
    float score;       ///< Anomaly score normalised by the decision threshold: below 1 is
                       ///< normal, 1 and above is an anomaly. Not a probability.
};

/**
 * @brief Common interface of the detectors (reference, baseline, ML).
 *
 * Same pattern as the ports: abstract, not copyable, protected non-virtual
 * destructor (the core never destroys a detector through this interface).
 */
class Detector
{
  public:
    Detector(const Detector&) = delete;
    Detector& operator=(const Detector&) = delete;

    /**
     * @brief Decides on one window from its feature vector.
     * @param features Feature vector of the window, of feature set kFeatureSetVersion.
     * @param result Decision and score; untouched on error.
     * @retval Ok Decided.
     * @retval InvalidArgument The detector is not configured.
     */
    virtual Status detect(const FeatureVector& features, DetectorResult& result) = 0;

  protected:
    Detector() = default;
    ~Detector() = default;
};

} // namespace ef::core

#endif /* CORE_DETECTOR_HPP */

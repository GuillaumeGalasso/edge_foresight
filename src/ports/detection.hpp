/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Detection record: result of the analysis of one window.
 *
 * Produced by the core for each processed window, published through the
 * transport port.
 *
 * @relation(SW-RES-001, scope=file)
 */

#ifndef PORTS_DETECTION_HPP
#define PORTS_DETECTION_HPP

#include <cstdint>

#include "model_version.hpp"

namespace ef
{

/// Verdict on one window of the monitored equipment.
enum class Decision : std::uint8_t
{
    Normal,  ///< The vibration matches the normal behaviour.
    Anomaly, ///< The vibration deviates from the normal behaviour.
};

/// Algorithm that produced the decision.
enum class DetectorType : std::uint8_t
{
    Ml,        ///< Machine-learning model.
    Baseline,  ///< Classical spectral detector, without learning.
    Reference, ///< Deterministic threshold detector, for integration tests (SW-DET-002).
};

/// Result of the analysis of one window.
struct Detection
{
    std::uint64_t window_end_us; ///< End of the window, in microseconds since start.
    float score;                 ///< Anomaly score normalised by the decision threshold:
                                 ///< below 1 is normal, 1 and above is an anomaly.
                                 ///< Not a probability.
    DetectorType detector;       ///< Algorithm that produced the decision.
    Decision decision;           ///< Verdict on the window.
    ModelVersion model_version;  ///< Version of the model used; meaningless for the baseline
                                 ///< and the reference detectors.
};

// Fields are ordered by decreasing alignment: the only padding allowed is at
// the end, to round the size up to the alignment of the structure.
static_assert(sizeof(Detection) == (sizeof(Detection::window_end_us) + sizeof(Detection::score) +
                                    sizeof(Detection::detector) + sizeof(Detection::decision) +
                                    sizeof(Detection::model_version) + alignof(Detection) - 1) /
                                       alignof(Detection) * alignof(Detection),
              "Detection has internal padding: order the fields by decreasing alignment");

} // namespace ef

#endif /* PORTS_DETECTION_HPP */
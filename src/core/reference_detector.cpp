/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file reference_detector.cpp
 * @brief Reference detector.
 */

#include "core/reference_detector.hpp"

#include <algorithm>
#include <cmath>

namespace ef::core
{

/// @relation(SW-DET-002, scope=function)
Status ReferenceDetector::configure(float threshold_mg)
{
    Status status = Status::InvalidArgument;

    // NaN fails the comparison: refused with 0 and the negative values.
    if ((threshold_mg > 0.0F) && !std::isinf(threshold_mg))
    {
        threshold_mg_ = threshold_mg;
        threshold_configured_ = true;
        status = Status::Ok;
    }

    return status;
}

/// @relation(SW-DET-001, scope=function)
/// @relation(SW-DET-002, scope=function)
Status ReferenceDetector::detect(const FeatureVector& features, DetectorResult& result)
{
    Status status = Status::InvalidArgument;

    if (threshold_configured_)
    {
        result.decision = Decision::Anomaly;

        result.score = std::max({features.values[kVibrationRmsX], features.values[kVibrationRmsY],
                                 features.values[kVibrationRmsZ]}) /
                       threshold_mg_;

        if (result.score < 1.0F)
        {
            result.decision = Decision::Normal;
        }
        status = Status::Ok;
    }

    return status;
}

/// @relation(SW-RES-001, scope=function)
DetectorType ReferenceDetector::type() const
{
    return DetectorType::Reference;
}

/// @relation(SW-RES-001, scope=function)
ModelVersion ReferenceDetector::model_version() const
{
    return ModelVersion{.major = 0, .minor = 0, .patch = 0};
}

} // namespace ef::core

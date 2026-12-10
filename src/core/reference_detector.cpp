/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file reference_detector.cpp
 * @brief Reference detector.
 */
#include <algorithm>
#include <cmath>

#include "core/reference_detector.hpp"

// TODO: ton code (ticket 9, step 2). These bodies only make the tests build.

namespace ef::core
{

Status ReferenceDetector::configure(float threshold_mg)
{
    Status status = Status::InvalidArgument;

    if ((threshold_mg > 0.0F) && !std::isinf(threshold_mg))
    {
        threshold_mg_ = threshold_mg;
        threshold_configured = true;
        status = Status::Ok;
    }

    return status;
}

Status ReferenceDetector::detect(const FeatureVector& features, DetectorResult& result)
{
    Status status = Status::InvalidArgument;

    if (threshold_configured)
    {
        result.decision = Decision::Anomaly;

        result.score = std::max({features.values[kVibrationRmsX], features.values[kVibrationRmsY],
                                 features.values[kVibrationRmsZ]}) /
                       threshold_mg_;

        if (result.score < 1)
        {
            result.decision = Decision::Normal;
        }
        status = Status::Ok;
    }

    return status;
}

} // namespace ef::core

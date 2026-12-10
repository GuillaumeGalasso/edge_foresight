/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file reference_detector.cpp
 * @brief Reference detector.
 */

#include "core/reference_detector.hpp"

// TODO: ton code (ticket 9, step 2). These bodies only make the tests build.

namespace ef::core
{

Status ReferenceDetector::configure(float threshold_mg)
{
    return Status::NotSupported;
}

Status ReferenceDetector::detect(const FeatureVector& features, DetectorResult& result)
{
    return Status::NotSupported;
}

} // namespace ef::core

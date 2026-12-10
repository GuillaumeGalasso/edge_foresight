/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_reference_detector.cpp
 * @brief Unit tests of the reference detector: configuration, threshold,
 *        score, determinism, use through the detector interface.
 */

#include <limits>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/detector.hpp"
#include "core/features.hpp"
#include "core/reference_detector.hpp"
#include "ports/detection.hpp"
#include "ports/status.hpp"

using ef::Decision;
using ef::Status;
using ef::core::Detector;
using ef::core::DetectorResult;
using ef::core::FeatureVector;
using ef::core::ReferenceDetector;

// A detector may hold a model or buffers: never copied.
static_assert(!std::is_copy_constructible_v<ReferenceDetector>);
static_assert(!std::is_copy_assignable_v<ReferenceDetector>);
// The core never destroys a detector through the interface.
static_assert(!std::is_destructible_v<Detector>);

namespace
{

constexpr float kThresholdMg = 100.0F;

/// Feature vector with the given vibration RMS on X, Y and Z.
FeatureVector rms(float x_mg, float y_mg, float z_mg)
{
    return FeatureVector{.values = {x_mg, y_mg, z_mg}};
}

/// Result that no detector produces, to see whether it was written.
constexpr DetectorResult kUntouched{.decision = Decision::Anomaly, .score = -1.0F};

} // namespace

ZTEST_SUITE(reference_detector, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_detect_before_configure_is_refused)
{
    ReferenceDetector detector;
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(1, 1, 1), result), Status::InvalidArgument);

    zassert_equal(result.score, kUntouched.score, "result written without a configuration");
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_invalid_thresholds_are_refused)
{
    ReferenceDetector detector;

    zassert_equal(detector.configure(0.0F), Status::InvalidArgument);
    zassert_equal(detector.configure(-1.0F), Status::InvalidArgument);
    zassert_equal(detector.configure(std::numeric_limits<float>::quiet_NaN()),
                  Status::InvalidArgument);
    zassert_equal(detector.configure(std::numeric_limits<float>::infinity()),
                  Status::InvalidArgument);

    DetectorResult result = kUntouched;
    zassert_equal(detector.detect(rms(1, 1, 1), result), Status::InvalidArgument,
                  "a refused threshold configured the detector");
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_refused_threshold_keeps_the_previous_one)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    zassert_equal(detector.configure(-5.0F), Status::InvalidArgument);
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(50, 0, 0), result), Status::Ok);

    zassert_equal(result.score, 0.5F, "the previous threshold was lost");
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_below_the_threshold_is_normal)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(50, 20, 10), result), Status::Ok);

    zassert_equal(result.decision, Decision::Normal);
    zassert_equal(result.score, 0.5F);
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_at_the_threshold_is_an_anomaly)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(100, 0, 0), result), Status::Ok);

    zassert_equal(result.decision, Decision::Anomaly);
    zassert_equal(result.score, 1.0F);
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_the_highest_axis_decides)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    DetectorResult result = kUntouched;

    // Only Z is above the threshold.
    zassert_equal(detector.detect(rms(10, 20, 250), result), Status::Ok);

    zassert_equal(result.decision, Decision::Anomaly);
    zassert_equal(result.score, 2.5F);
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_no_vibration_scores_zero)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(0, 0, 0), result), Status::Ok);

    zassert_equal(result.decision, Decision::Normal);
    zassert_equal(result.score, 0.0F);
}

/// @relation(SW-DET-002, scope=function)
ZTEST(reference_detector, test_same_features_give_the_same_result)
{
    ReferenceDetector detector;
    zassert_equal(detector.configure(kThresholdMg), Status::Ok);
    DetectorResult first = kUntouched;
    DetectorResult second = kUntouched;

    zassert_equal(detector.detect(rms(70, 130, 90), first), Status::Ok);
    zassert_equal(detector.detect(rms(70, 130, 90), second), Status::Ok);

    zassert_equal(first.decision, second.decision);
    zassert_equal(first.score, second.score);
}

/// @relation(SW-DET-001, scope=function)
ZTEST(reference_detector, test_works_through_the_detector_interface)
{
    ReferenceDetector reference;
    zassert_equal(reference.configure(kThresholdMg), Status::Ok);
    Detector& detector = reference;
    DetectorResult result = kUntouched;

    zassert_equal(detector.detect(rms(300, 0, 0), result), Status::Ok);

    zassert_equal(result.decision, Decision::Anomaly);
    zassert_equal(result.score, 3.0F);
}

/// @relation(SW-RES-001, scope=function)
ZTEST(reference_detector, test_type_is_reference)
{
    const ReferenceDetector detector;

    zassert_equal(detector.type(), ef::DetectorType::Reference);
}

/// @relation(SW-RES-001, scope=function)
ZTEST(reference_detector, test_model_version_is_zero)
{
    const ReferenceDetector detector;

    const ef::ModelVersion version = detector.model_version();

    zassert_equal(version.major, 0U);
    zassert_equal(version.minor, 0U);
    zassert_equal(version.patch, 0U);
}

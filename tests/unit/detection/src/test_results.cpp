/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_results.cpp
 * @brief Unit tests of the results: content of the detection record, one
 *        record per window, published and dropped counts.
 */

#include <cstdint>
#include <type_traits>

#include <zephyr/ztest.h>

#include "core/acquisition_types.hpp"
#include "core/detector.hpp"
#include "core/reference_detector.hpp"
#include "core/results.hpp"
#include "fakes/fake_transport.hpp"
#include "ports/detection.hpp"
#include "ports/model_version.hpp"
#include "ports/status.hpp"

using ef::Decision;
using ef::DetectorType;
using ef::ModelVersion;
using ef::Status;
using ef::core::Detector;
using ef::core::DetectorResult;
using ef::core::FeatureVector;
using ef::core::ReferenceDetector;
using ef::core::Results;
using ef::core::WindowInfo;
using ef::test::FakeTransport;

// Holds a reference to the transport and a count: not copyable.
static_assert(!std::is_copy_constructible_v<Results>);
static_assert(!std::is_copy_assignable_v<Results>);

namespace
{

/// Detector with a model, to check that the type and the version come from the detector.
class ModelDetector final : public Detector
{
  public:
    Status detect(const FeatureVector& /*features*/, DetectorResult& /*result*/) override
    {
        return Status::Ok;
    }

    [[nodiscard]] DetectorType type() const override
    {
        return DetectorType::Ml;
    }

    [[nodiscard]] ModelVersion model_version() const override
    {
        return ModelVersion{.major = 1, .minor = 2, .patch = 3};
    }
};

constexpr WindowInfo kInfo{.first_seq = 512, .lost_samples = 0, .end_us = 6'536'000};
constexpr DetectorResult kAnomaly{.decision = Decision::Anomaly, .score = 2.5F};

FakeTransport transport;

void reset(void* /*fixture*/)
{
    transport.clear();
    transport.set_dropped_count(0);
}

} // namespace

ZTEST_SUITE(results, nullptr, nullptr, reset, nullptr, nullptr);

/// @relation(SW-RES-001, scope=function)
ZTEST(results, test_record_carries_the_window_end_the_decision_and_the_score)
{
    Results results{transport};
    const ReferenceDetector detector;

    results.publish(kInfo, kAnomaly, detector);

    zassert_equal(transport.detection_count(), 1U);
    const ef::Detection& record = transport.last_detection();
    zassert_equal(record.window_end_us, 6'536'000U);
    zassert_equal(record.decision, Decision::Anomaly);
    zassert_equal(record.score, 2.5F);
}

/// @relation(SW-RES-001, scope=function)
ZTEST(results, test_record_carries_the_type_and_the_model_of_the_detector)
{
    Results results{transport};
    const ModelDetector detector;

    results.publish(kInfo, kAnomaly, detector);

    const ef::Detection& record = transport.last_detection();
    zassert_equal(record.detector, DetectorType::Ml);
    zassert_equal(record.model_version.major, 1U);
    zassert_equal(record.model_version.minor, 2U);
    zassert_equal(record.model_version.patch, 3U);
}

/// @relation(SW-RES-001, scope=function)
ZTEST(results, test_record_of_the_reference_detector)
{
    Results results{transport};
    const ReferenceDetector detector;
    constexpr DetectorResult kNormal{.decision = Decision::Normal, .score = 0.25F};

    results.publish(kInfo, kNormal, detector);

    const ef::Detection& record = transport.last_detection();
    zassert_equal(record.detector, DetectorType::Reference);
    zassert_equal(record.decision, Decision::Normal);
    zassert_equal(record.score, 0.25F);
    zassert_equal(record.model_version.major, 0U);
}

/// @relation(SW-RES-002, scope=function)
ZTEST(results, test_each_window_gives_one_record)
{
    Results results{transport};
    const ReferenceDetector detector;

    for (std::uint64_t window = 1; window <= 3U; ++window)
    {
        const WindowInfo info{.first_seq = 0, .lost_samples = 0, .end_us = window * 512'000U};
        results.publish(info, kAnomaly, detector);
    }

    zassert_equal(transport.detection_count(), 3U);
    zassert_equal(transport.last_detection().window_end_us, 3U * 512'000U, "order changed");
    zassert_equal(transport.health_count(), 0U, "a detection went out as a health record");
}

/// @relation(SW-RES-002, scope=function)
ZTEST(results, test_published_records_are_counted)
{
    Results results{transport};
    const ReferenceDetector detector;
    zassert_equal(results.published_count(), 0U);

    results.publish(kInfo, kAnomaly, detector);
    results.publish(kInfo, kAnomaly, detector);

    zassert_equal(results.published_count(), 2U);
}

/// @relation(SW-RES-002, scope=function)
ZTEST(results, test_dropped_records_come_from_the_transport)
{
    Results results{transport};
    transport.set_dropped_count(7);

    zassert_equal(results.dropped_count(), 7U);
}

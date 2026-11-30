/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_replay_contract.cpp
 * @brief Sensor port contract suite, run on the replay sensor adapter (ADR-0008).
 */

#include <chrono>

#include <zephyr/ztest.h>

#include "adapters/replay/replay_sensor.hpp"
#include "contract/sensor/sensor_contract.hpp"
#include "fakes/fake_clock.hpp"
#include "recordings/normal.hpp"

using namespace std::chrono_literals;
using ef::SensorConfig;
using ef::Status;
using ef::adapter::replay::AtEnd;
using ef::adapter::replay::Fault;
using ef::adapter::replay::ReplayConfig;
using ef::adapter::replay::ReplaySensor;
using ef::test::FakeClock;
namespace contract = ef::test::sensor_contract;

namespace
{

constexpr SensorConfig kConfig{.frequency_hz = ef::recordings::kNormal.frequency_hz,
                               .range_g = ef::recordings::kNormal.range_g};

/// Fresh replay of the normal recording, paced by a fake clock.
struct PreparedReplay
{
    FakeClock clock;
    ReplaySensor sensor{
        clock, ef::recordings::kNormal,
        ReplayConfig{.at_end = AtEnd::Stop, .fault = Fault::None, .respond_samples = 0}};

    /// Makes 10 samples due at 1 kHz: more than the contract needs.
    auto ready()
    {
        return [this] { zassert_equal(clock.advance(10ms), Status::Ok); };
    }
};

} // namespace

ZTEST_SUITE(sensor_contract_on_replay, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(sensor_contract_on_replay, test_start_with_supported_config)
{
    PreparedReplay prepared;
    contract::check_start_with_supported_config(prepared.sensor, kConfig, prepared.ready());
}

ZTEST(sensor_contract_on_replay, test_start_when_started_is_refused)
{
    PreparedReplay prepared;
    contract::check_start_when_started_is_refused(prepared.sensor, kConfig, prepared.ready());
}

ZTEST(sensor_contract_on_replay, test_read_when_stopped_returns_no_sample)
{
    PreparedReplay prepared;
    contract::check_read_when_stopped_returns_no_sample(prepared.sensor, kConfig, prepared.ready());
}

ZTEST(sensor_contract_on_replay, test_count_never_exceeds_buffer)
{
    PreparedReplay prepared;
    contract::check_count_never_exceeds_buffer(prepared.sensor, kConfig, prepared.ready());
}

ZTEST(sensor_contract_on_replay, test_sequence_numbers_are_consecutive)
{
    PreparedReplay prepared;
    contract::check_sequence_numbers_are_consecutive(prepared.sensor, kConfig, prepared.ready());
}

ZTEST(sensor_contract_on_replay, test_stop_twice_succeeds)
{
    PreparedReplay prepared;
    contract::check_stop_twice_succeeds(prepared.sensor, kConfig, prepared.ready());
}

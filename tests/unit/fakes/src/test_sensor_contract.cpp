/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_sensor_contract.cpp
 * @brief Sensor port contract suite, run on the fake sensor (ADR-0008).
 */

#include <array>

#include <zephyr/ztest.h>

#include "contract/sensor/sensor_contract.hpp"
#include "fakes/fake_sensor.hpp"
#include "ports/sensor.hpp"

using ef::Sample;
using ef::SensorConfig;
using ef::test::FakeSensor;
namespace contract = ef::test::sensor_contract;

namespace
{

constexpr SensorConfig kConfig{.frequency_hz = 1'000, .range_g = 2};

// More than kMinSamples consecutive samples, so every check has enough to read.
constexpr std::array<Sample, 2 * contract::kMinSamples> kSamples = []
{
    std::array<Sample, 2 * contract::kMinSamples> samples{};
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        samples[i] = {.seq_num = static_cast<std::uint32_t>(i),
                      .accel_x_mg = 0,
                      .accel_y_mg = 0,
                      .accel_z_mg = 1'000};
    }
    return samples;
}();

/// Fresh fake prepared as the contract suite requires.
struct PreparedFake
{
    PreparedFake() { fake.load(kSamples); }
    FakeSensor fake;
};

} // namespace

ZTEST_SUITE(sensor_contract_on_fake, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(sensor_contract_on_fake, test_start_with_supported_config)
{
    PreparedFake prepared;
    contract::check_start_with_supported_config(prepared.fake, kConfig);
}

ZTEST(sensor_contract_on_fake, test_start_when_started_is_refused)
{
    PreparedFake prepared;
    contract::check_start_when_started_is_refused(prepared.fake, kConfig);
}

ZTEST(sensor_contract_on_fake, test_read_when_stopped_returns_no_sample)
{
    PreparedFake prepared;
    contract::check_read_when_stopped_returns_no_sample(prepared.fake, kConfig);
}

ZTEST(sensor_contract_on_fake, test_count_never_exceeds_buffer)
{
    PreparedFake prepared;
    contract::check_count_never_exceeds_buffer(prepared.fake, kConfig);
}

ZTEST(sensor_contract_on_fake, test_sequence_numbers_are_consecutive)
{
    PreparedFake prepared;
    contract::check_sequence_numbers_are_consecutive(prepared.fake, kConfig);
}

ZTEST(sensor_contract_on_fake, test_stop_twice_succeeds)
{
    PreparedFake prepared;
    contract::check_stop_twice_succeeds(prepared.fake, kConfig);
}

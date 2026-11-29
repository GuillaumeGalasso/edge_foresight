/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_fake_sensor.cpp
 * @brief Unit tests of the fake sensor: behaviour specific to the fake.
 *
 * The behaviour required by the port is checked by the contract suite
 * (test_sensor_contract.cpp).
 */

#include <array>
#include <cstddef>

#include <zephyr/ztest.h>

#include "fakes/fake_sensor.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using ef::Sample;
using ef::Sensor;
using ef::SensorConfig;
using ef::Status;
using ef::test::FakeSensor;

namespace
{

constexpr SensorConfig kConfig{.frequency_hz = 1'000, .range_g = 2};

constexpr std::array<Sample, 3> kSamples{{
    {.seq_num = 10, .accel_x_mg = 1, .accel_y_mg = 2, .accel_z_mg = 1'000},
    {.seq_num = 11, .accel_x_mg = -1, .accel_y_mg = 0, .accel_z_mg = 999},
    {.seq_num = 12, .accel_x_mg = 3, .accel_y_mg = -2, .accel_z_mg = 1'001},
}};

} // namespace

ZTEST_SUITE(fake_sensor, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(fake_sensor, test_returns_loaded_samples_in_order)
{
    FakeSensor fake;
    fake.load(kSamples);
    Sensor& sensor = fake;
    zassert_equal(sensor.start(kConfig), Status::Ok);

    std::array<Sample, kSamples.size()> buffer{};
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);

    zassert_equal(count, kSamples.size());
    for (std::size_t i = 0; i < kSamples.size(); ++i)
    {
        zassert_equal(buffer[i].seq_num, kSamples[i].seq_num);
        zassert_equal(buffer[i].accel_z_mg, kSamples[i].accel_z_mg);
    }
}

ZTEST(fake_sensor, test_returns_no_sample_after_the_last_one)
{
    FakeSensor fake;
    fake.load(kSamples);
    Sensor& sensor = fake;
    zassert_equal(sensor.start(kConfig), Status::Ok);

    std::array<Sample, kSamples.size()> buffer{};
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);

    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(count, 0U);
    zassert_equal(fake.remaining(), 0U);
}

ZTEST(fake_sensor, test_fails_on_the_chosen_read_only)
{
    FakeSensor fake;
    fake.load(kSamples);
    fake.fail_on_read(2, Status::IoError);
    Sensor& sensor = fake;
    zassert_equal(sensor.start(kConfig), Status::Ok);

    std::array<Sample, 1> buffer{};
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(buffer[0].seq_num, 10U);

    count = 1;
    zassert_equal(sensor.read(buffer, count), Status::IoError);
    zassert_equal(count, 0U);

    // The failure consumed no sample: the next read continues with the next one.
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(count, 1U);
    zassert_equal(buffer[0].seq_num, 11U);
    zassert_equal(fake.read_calls(), 3U);
}

ZTEST(fake_sensor, test_failed_start_does_not_start_the_acquisition)
{
    FakeSensor fake;
    fake.load(kSamples);
    fake.fail_next_start(Status::IoError);
    Sensor& sensor = fake;

    zassert_equal(sensor.start(kConfig), Status::IoError);
    zassert_false(fake.started());

    // The failure applies once: the next start succeeds.
    zassert_equal(sensor.start(kConfig), Status::Ok);
    zassert_true(fake.started());
}

ZTEST(fake_sensor, test_keeps_the_configuration_of_the_last_start)
{
    FakeSensor fake;
    Sensor& sensor = fake;

    zassert_equal(sensor.start(kConfig), Status::Ok);

    zassert_equal(fake.config().frequency_hz, kConfig.frequency_hz);
    zassert_equal(fake.config().range_g, kConfig.range_g);
}

ZTEST(fake_sensor, test_gap_in_loaded_sequence_numbers_is_returned_as_is)
{
    constexpr std::array<Sample, 2> kWithGap{{
        {.seq_num = 1, .accel_x_mg = 0, .accel_y_mg = 0, .accel_z_mg = 1'000},
        {.seq_num = 3, .accel_x_mg = 0, .accel_y_mg = 0, .accel_z_mg = 1'000},
    }};
    FakeSensor fake;
    fake.load(kWithGap);
    Sensor& sensor = fake;
    zassert_equal(sensor.start(kConfig), Status::Ok);

    std::array<Sample, 2> buffer{};
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);

    // Lets core tests simulate a lost sample.
    zassert_equal(buffer[1].seq_num - buffer[0].seq_num, 2U);
}

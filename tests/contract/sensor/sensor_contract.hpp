/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file sensor_contract.hpp
 * @brief Contract test suite of the sensor port, run on every implementation.
 *
 * Each check takes the sensor only through the port interface. The test
 * application of an implementation calls each check from its own test case,
 * with a fresh instance prepared as follows:
 *
 * - the acquisition is stopped;
 * - start() with the given configuration succeeds;
 * - after start() then a call to @p ready, at least kMinSamples samples can be
 *   read at once.
 *
 * @p ready lets an implementation make samples available after start(): a
 * paced implementation advances its fake clock; one whose samples are ready at
 * once passes nothing (NoPreparation). Each check stops the acquisition before
 * returning.
 */

#ifndef CONTRACT_SENSOR_SENSOR_CONTRACT_HPP
#define CONTRACT_SENSOR_SENSOR_CONTRACT_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <zephyr/ztest.h>

#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::test::sensor_contract
{

/// Samples an implementation must have ready after start() for these checks.
inline constexpr std::size_t kMinSamples = 4;

/// Default preparation: samples are ready as soon as the acquisition starts.
struct NoPreparation
{
    void operator()() const {}
};

/**
 * @brief start() with a supported configuration succeeds.
 * @relation(SW-SNS-001, scope=function)
 */
template <typename Ready = NoPreparation>
void check_start_with_supported_config(Sensor& sensor, SensorConfig config, Ready ready = Ready{})
{
    static_cast<void>(ready);
    zassert_equal(sensor.start(config), Status::Ok);
    zassert_equal(sensor.stop(), Status::Ok);
}

/**
 * @brief start() on a started acquisition is refused and leaves it running.
 * @relation(SW-SNS-001, scope=function)
 */
template <typename Ready = NoPreparation>
void check_start_when_started_is_refused(Sensor& sensor, SensorConfig config, Ready ready = Ready{})
{
    zassert_equal(sensor.start(config), Status::Ok);
    ready();

    zassert_equal(sensor.start(config), Status::InvalidArgument);

    std::array<Sample, 1> buffer{};
    std::size_t count = 0;
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(count, 1U, "acquisition no longer running after the refused start()");
    zassert_equal(sensor.stop(), Status::Ok);
}

/**
 * @brief read() returns OK with no sample when the acquisition is stopped,
 *        before the first start() and after stop().
 * @relation(SW-SNS-002, scope=function)
 */
template <typename Ready = NoPreparation>
void check_read_when_stopped_returns_no_sample(Sensor& sensor, SensorConfig config,
                                               Ready ready = Ready{})
{
    static_cast<void>(ready);
    std::array<Sample, kMinSamples> buffer{};
    std::size_t count = 1;

    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(count, 0U);

    zassert_equal(sensor.start(config), Status::Ok);
    zassert_equal(sensor.stop(), Status::Ok);

    count = 1;
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_equal(count, 0U);
}

/**
 * @brief read() never returns more samples than the buffer holds, including
 *        for an empty buffer.
 * @relation(SW-SNS-002, scope=function)
 */
template <typename Ready = NoPreparation>
void check_count_never_exceeds_buffer(Sensor& sensor, SensorConfig config, Ready ready = Ready{})
{
    zassert_equal(sensor.start(config), Status::Ok);
    ready();

    std::size_t count = 1;
    zassert_equal(sensor.read(std::span<Sample>{}, count), Status::Ok);
    zassert_equal(count, 0U);

    std::array<Sample, kMinSamples - 1> buffer{};
    zassert_equal(sensor.read(buffer, count), Status::Ok);
    zassert_true(count <= buffer.size());

    zassert_equal(sensor.stop(), Status::Ok);
}

/**
 * @brief Sequence numbers increase by one per sample, across read() calls.
 * @relation(SW-SNS-002, scope=function)
 */
template <typename Ready = NoPreparation>
void check_sequence_numbers_are_consecutive(Sensor& sensor, SensorConfig config,
                                            Ready ready = Ready{})
{
    zassert_equal(sensor.start(config), Status::Ok);
    ready();

    std::array<Sample, kMinSamples> received{};
    std::size_t total = 0;
    while (total < received.size())
    {
        std::size_t count = 0;
        // One sample per call, so consecutive numbers are also checked across calls.
        zassert_equal(sensor.read(std::span<Sample>{received}.subspan(total, 1), count),
                      Status::Ok);
        zassert_equal(count, 1U, "fewer than kMinSamples samples ready after start()");
        total += count;
    }
    for (std::size_t i = 1; i < received.size(); ++i)
    {
        const std::uint32_t step = received[i].seq_num - received[i - 1].seq_num;
        zassert_equal(step, 1U, "sample %zu: sequence number not incremented by one", i);
    }

    zassert_equal(sensor.stop(), Status::Ok);
}

/**
 * @brief stop() succeeds on a started and on a stopped acquisition.
 * @relation(SW-SNS-003, scope=function)
 */
template <typename Ready = NoPreparation>
void check_stop_twice_succeeds(Sensor& sensor, SensorConfig config, Ready ready = Ready{})
{
    static_cast<void>(ready);
    zassert_equal(sensor.stop(), Status::Ok);
    zassert_equal(sensor.start(config), Status::Ok);
    zassert_equal(sensor.stop(), Status::Ok);
    zassert_equal(sensor.stop(), Status::Ok);
}

} // namespace ef::test::sensor_contract

#endif // CONTRACT_SENSOR_SENSOR_CONTRACT_HPP

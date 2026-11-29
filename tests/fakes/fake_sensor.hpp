/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_sensor.hpp
 * @brief Fake of the sensor port: samples and failures chosen by the test.
 */

#ifndef FAKES_FAKE_SENSOR_HPP
#define FAKES_FAKE_SENSOR_HPP

#include <cstddef>
#include <span>

#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::test
{

/**
 * @brief Sensor that returns the samples loaded by the test, in order.
 *
 * The samples are returned as given, sequence numbers included, so a test can
 * also feed a gap to simulate lost samples. All samples are available at once
 * after start(): there is no notion of time. The fake follows the sensor port
 * contract (SW-SNS-001 to SW-SNS-003) and passes its contract suite.
 *
 * Not thread-safe: tests drive it from one thread.
 */
class FakeSensor final : public Sensor
{
  public:
    FakeSensor() = default;

    /// @copydoc ef::Sensor::start
    Status start(SensorConfig config) override;

    /// @copydoc ef::Sensor::read
    Status read(std::span<Sample> samples, std::size_t& count) override;

    /// @copydoc ef::Sensor::stop
    Status stop() override;

    /**
     * @brief Sets the samples returned by the next reads, from the first one.
     * @param[in] samples Samples owned by the test; they must outlive the reads.
     */
    void load(std::span<const Sample> samples);

    /**
     * @brief Makes the next start() fail once, without starting the acquisition.
     * @param[in] status Status returned by that start(), for example Status::IoError.
     */
    void fail_next_start(Status status);

    /**
     * @brief Makes one future read() fail, without consuming any sample.
     * @param[in] call   Number of that read() call, counted from 1 since construction.
     * @param[in] status Status returned by that call, for example Status::IoError.
     */
    void fail_on_read(std::size_t call, Status status);

    /// @return True between a successful start() and the next stop().
    [[nodiscard]] bool started() const { return started_; }

    /// @return Configuration given to the last successful start().
    [[nodiscard]] SensorConfig config() const { return config_; }

    /// @return Number of read() calls since construction.
    [[nodiscard]] std::size_t read_calls() const { return read_calls_; }

    /// @return Number of loaded samples not yet returned.
    [[nodiscard]] std::size_t remaining() const { return samples_.size() - next_; }

  private:
    std::span<const Sample> samples_{}; ///< Samples loaded by the test.
    std::size_t next_{0};               ///< Index of the next sample to return.
    std::size_t read_calls_{0};         ///< read() calls since construction.
    std::size_t failing_read_{0};       ///< read() call that fails; 0 for none.
    Status read_failure_{Status::Ok};   ///< Status of the failing read().
    Status start_failure_{Status::Ok};  ///< Status of the next start(); Ok for none.
    SensorConfig config_{};             ///< Configuration of the last successful start().
    bool started_{false};               ///< Acquisition running.
};

} // namespace ef::test

#endif // FAKES_FAKE_SENSOR_HPP

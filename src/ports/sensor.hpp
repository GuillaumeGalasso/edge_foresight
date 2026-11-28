/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Sensor port: acquisition of three-axis acceleration samples.
 *
 * @relation(SW-PORT-002, scope=file)
 */

#ifndef PORTS_SENSOR_HPP
#define PORTS_SENSOR_HPP

#include <cstddef>
#include <cstdint>
#include <span>

#include "status.hpp"

namespace ef
{

/// One acceleration sample.
struct Sample
{
    std::uint32_t seq_num;   ///< Incremented by one per sample; wraps around, compare with unsigned
                             ///< subtraction.
    std::int16_t accel_x_mg; ///< Acceleration on X axis in milli-g.
    std::int16_t accel_y_mg; ///< Acceleration on Y axis in milli-g.
    std::int16_t accel_z_mg; ///< Acceleration on Z axis in milli-g.
};

/// Acquisition settings requested by the core.
struct SensorConfig
{
    std::uint32_t frequency_hz; ///< Output data rate, in hertz.
    std::uint8_t range_g;       ///< Measurement range, in g.
};

/**
 * @brief Source of acceleration samples.
 *
 * Not thread-safe: all operations must be called from the same thread.
 * Not copyable: an adapter owns a hardware or file resource.
 */
class Sensor
{
  public:
    Sensor(const Sensor&) = delete;
    Sensor& operator=(const Sensor&) = delete;

    /**
     * @brief Configure and start the acquisition.
     *
     * May block briefly while the sensor is configured.
     *
     * @param[in] config Requested acquisition settings.
     *
     * @retval Status::Ok              Acquisition started.
     * @retval Status::InvalidArgument The configuration is not supported.
     * @retval Status::IoError         The sensor is absent or did not respond.
     *
     * @relation(SW-SNS-001, scope=function)
     */
    virtual Status start(SensorConfig config) = 0;

    /**
     * @brief Read the samples acquired since the previous call, up to the buffer size.
     *
     * Returns immediately, without waiting for new samples. Sequence numbers
     * increase by one per sample, so the caller can detect lost samples.
     * The buffer is provided by the caller and is not kept after the call.
     *
     * @param[out] samples Buffer to fill; its size is the maximum number of samples.
     * @param[out] count   Number of samples written, from 0 to the buffer size.
     *
     * @retval Status::Ok      Samples read; @p count may be 0.
     * @retval Status::IoError The sensor reported a failure; @p count is 0.
     *
     * @relation(SW-SNS-002, scope=function)
     */
    virtual Status read(std::span<Sample> samples, std::size_t& count) = 0;

    /**
     * @brief Stop the acquisition.
     *
     * Succeeds when called on a stopped sensor.
     *
     * @retval Status::Ok      Acquisition stopped, or already stopped.
     * @retval Status::IoError The sensor did not respond; the acquisition is considered stopped.
     *
     * @relation(SW-SNS-003, scope=function)
     */
    virtual Status stop() = 0;

  protected:
    Sensor() = default;
    ~Sensor() = default;
};

} // namespace ef

#endif /* PORTS_SENSOR_HPP */
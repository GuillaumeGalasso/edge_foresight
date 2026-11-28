/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Health record: state and counters of the device.
 *
 * Built by the core at a configurable period, published through the
 * transport port.
 *
 * @relation(SW-HLTH-001, scope=file)
 * @relation(SW-HLTH-002, scope=file)
 * @relation(SW-HLTH-003, scope=file)
 */

#ifndef PORTS_HEALTH_HPP
#define PORTS_HEALTH_HPP

#include <cstdint>

#include "model_version.hpp"

namespace ef
{

/// Operating state of the device as a whole.
enum class OperatingState : std::uint8_t
{
    Initializing, ///< Start-up in progress; no detection yet.
    Running,      ///< Nominal operation.
    Degraded,     ///< Detection continues with reduced capability (e.g. baseline detector only).
    Fault,        ///< Detection stopped; diagnostics remain available.
};

/**
 * @brief Counters of what the device did since start.
 *
 * Each counter only increases and saturates at its maximum value instead of wrapping.
 */
struct ActivityCounters
{
    std::uint32_t samples_acquired;     ///< Samples read from the sensor.
    std::uint32_t samples_lost;         ///< Samples detected as lost (sequence gaps, overflow).
    std::uint32_t windows_processed;    ///< Windows analysed by a detector.
    std::uint32_t detections_published; ///< Detection records passed to the transport.
    std::uint32_t log_messages_dropped; ///< Log messages dropped by the log port.
    std::uint32_t publications_dropped; ///< Records dropped by the transport port.
};

/**
 * @brief Number of errors per module since start.
 *
 * Each counter only increases and saturates at its maximum value instead of wrapping.
 */
struct ModuleErrors
{
    std::uint32_t sensor;      ///< Errors reported by the sensor.
    std::uint32_t acquisition; ///< Errors of the acquisition: sequence or buffer faults.
    std::uint32_t detector;    ///< Errors of the detectors: inference or model faults.
    std::uint32_t transport;   ///< Errors reported by the transport.
    std::uint32_t log;         ///< Errors reported by the log.
};

/// Health record of the device.
struct Health
{
    std::uint64_t uptime_us;    ///< Time since start, in microseconds.
    ActivityCounters activity;  ///< What the device did.
    ModuleErrors errors;        ///< Where errors occurred.
    ModelVersion model_version; ///< Version of the active model.
    OperatingState state;       ///< Operating state of the device.
};

// Fields are ordered by decreasing alignment: the only padding allowed is at
// the end, to round the size up to the alignment of the structure.
static_assert(sizeof(Health) ==
                  (sizeof(Health::uptime_us) + sizeof(Health::activity) + sizeof(Health::errors) +
                   sizeof(Health::model_version) + sizeof(Health::state) + alignof(Health) - 1) /
                      alignof(Health) * alignof(Health),
              "Health has internal padding: order the fields by decreasing alignment");

} // namespace ef

#endif /* PORTS_HEALTH_HPP */
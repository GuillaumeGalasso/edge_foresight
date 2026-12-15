/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Health component: builds the health record from the counters of the
 * core and of the ports, and publishes it.
 *
 * @relation(SW-HLTH-001, scope=file)
 * @relation(SW-HLTH-002, scope=file)
 * @relation(SW-HLTH-003, scope=file)
 * @relation(SW-HLTH-004, scope=file)
 */

#ifndef CORE_HEALTH_MONITOR_HPP
#define CORE_HEALTH_MONITOR_HPP

#include <cstdint>

#include "core/acquisition_types.hpp"
#include "ports/clock.hpp"
#include "ports/health.hpp"
#include "ports/log.hpp"
#include "ports/model_version.hpp"
#include "ports/operating_state.hpp"
#include "ports/transport.hpp"

namespace ef::core
{

/// What the core reports to the health component: its counters and its state, read at one call.
struct CoreStatus
{
    AcquisitionCounters acquisition;    ///< Counters of the collector and of the acquisition.
    std::uint32_t windows_processed;    ///< Windows analysed and published.
    std::uint32_t detection_errors;     ///< Windows whose features or detection failed.
    std::uint32_t detections_published; ///< Detection records passed to the transport.
    ModelVersion model_version;         ///< Version of the active model.
    OperatingState state;               ///< Operating state of the device.
};

/**
 * @brief Builds the health record and publishes it through the transport port.
 *
 * The record (ports/health.hpp) is built from the status of the core and from
 * the ports themselves:
 * - uptime: the clock, since start-up of the device;
 * - samples acquired: samples_acquired of the collector;
 * - samples lost: sequence gaps + overflow drops;
 * - windows processed, detections published, model version, state: as given;
 * - log messages dropped, publications dropped: the log and transport ports;
 * - errors: sensor = read errors + silences, acquisition = gap events +
 *   overflow episodes, detector = detection errors; transport and log report
 *   no error of their own (their losses are the dropped counts above), so 0.
 *
 * Every sum saturates (saturating_add()). Stateless between calls; called by
 * one thread at a time (the health thread). Not copyable; the ports must
 * outlive it.
 */
class HealthMonitor final
{
  public:
    /**
     * @param clock Time since start-up, for the uptime.
     * @param log Log port, for its dropped messages.
     * @param transport Transport port: destination of the record, and its dropped records.
     */
    HealthMonitor(const Clock& clock, const Log& log, Transport& transport);

    HealthMonitor(const HealthMonitor&) = delete;
    HealthMonitor& operator=(const HealthMonitor&) = delete;

    /**
     * @brief Builds the health record from @p status and the ports, then publishes it.
     * @param status Counters and state of the core, read by the caller.
     */
    void publish(const CoreStatus& status);

  private:
    const Clock& clock_;
    const Log& log_;
    Transport& transport_;
};

} // namespace ef::core

#endif /* CORE_HEALTH_MONITOR_HPP */

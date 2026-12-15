/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Status of the core: its counters and its state, read at one call.
 *
 * Built by the application (Application::status()), read by whoever observes
 * it: the health component, later the diagnostic shell. A plain value, copied:
 * it knows nothing of threads.
 *
 * @relation(SW-HLTH-001, scope=file)
 */

#ifndef CORE_CORE_STATUS_HPP
#define CORE_CORE_STATUS_HPP

#include <cstdint>

#include "core/acquisition_types.hpp"
#include "ports/model_version.hpp"
#include "ports/operating_state.hpp"

namespace ef::core
{

/// Counters and state of the core, read one by one (not a snapshot taken at one instant).
struct CoreStatus
{
    AcquisitionCounters acquisition;    ///< Counters of the collector and of the acquisition.
    std::uint32_t windows_processed;    ///< Windows analysed and published.
    std::uint32_t detection_errors;     ///< Windows whose features or detection failed.
    std::uint32_t detections_published; ///< Detection records passed to the transport.
    ModelVersion model_version;         ///< Version of the active model.
    OperatingState state;               ///< Operating state of the device.
};

} // namespace ef::core

#endif /* CORE_CORE_STATUS_HPP */

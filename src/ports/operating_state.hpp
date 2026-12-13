/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Operating state of the device, shared by the state machine of the
 * core and the health record.
 *
 * @relation(SW-APP-002, scope=file)
 * @relation(SW-HLTH-003, scope=file)
 */

#ifndef PORTS_OPERATING_STATE_HPP
#define PORTS_OPERATING_STATE_HPP

#include <cstdint>

namespace ef
{

/// Operating state of the device as a whole; transitions in the architecture (operating states).
enum class OperatingState : std::uint8_t
{
    Initializing, ///< Start-up in progress; no detection yet.
    Running,      ///< Nominal operation.
    Degraded,     ///< Detection continues with reduced capability: link to the upper layer lost
                  ///< (records dropped), or baseline detector only.
    Fault,        ///< Detection stopped; diagnostics remain available.
};

} // namespace ef

#endif /* PORTS_OPERATING_STATE_HPP */

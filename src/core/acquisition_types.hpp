/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file acquisition_types.hpp
 * @brief Sizes, configuration, counters and window information of the
 * acquisition.
 *
 * @relation(SW-ACQ-004, scope=file)
 */

#ifndef CORE_ACQUISITION_TYPES_HPP
#define CORE_ACQUISITION_TYPES_HPP

#include <cstddef>
#include <cstdint>

#include "core/buffered_sample.hpp"
#include "core/ring_buffer.hpp"
#include "ports/sensor.hpp"

namespace ef::core
{

/// Entries of the sample ring buffer (about 4 s at 1 kHz).
inline constexpr std::size_t kRingCapacity = 4096;

/// Largest window length accepted at start.
inline constexpr std::size_t kMaxWindowLength = 2048;

// The concurrency note requires room for two windows of the largest length.
static_assert(kRingCapacity >= 2 * kMaxWindowLength,
              "the ring buffer must hold two windows of the largest length");

/// Ring buffer between the sample collector and the windower.
using SampleRing = RingBuffer<BufferedSample, kRingCapacity>;

/// State of the sensor, as seen by the collector.
enum class SensorFault : std::uint8_t
{
    None,    ///< Samples arrive.
    IoError, ///< The last read failed.
    Silent   ///< No sample for longer than the silence time-out (set by the acquisition).
};

/// Health counters of the collector, cumulative since construction. All saturate at their
/// maximum, except samples_received.
struct CollectorCounters
{
    std::uint32_t sequence_gaps;  ///< Samples missing from the numbering (lost upstream).
    std::uint32_t overflow_drops; ///< Samples dropped because the ring buffer was full.
    std::uint32_t read_errors;    ///< Failed reads of the sensor.
    /// Samples delivered by the sensor, dropped ones included. Wraps around (about 50 days at
    /// 1 kHz), never saturates: the acquisition compares two values with != to see activity.
    std::uint32_t samples_received;
    std::uint32_t samples_acquired;  ///< Same count as samples_received, but saturates (health).
    std::uint32_t gap_events;        ///< Gaps in the numbering, one per gap whatever its size.
    std::uint32_t overflow_episodes; ///< Episodes of a full ring buffer, one per episode.
};

/// Health counters of the acquisition, cumulative since construction: those of the collector,
/// plus those that only the acquisition sees.
struct AcquisitionCounters
{
    CollectorCounters collector; ///< Counted by the collector, returned as they are.
    std::uint32_t silences;      ///< Silence episodes, detected by the acquisition (clock).
};

/// Window shape, fixed at start.
struct WindowConfig
{
    std::size_t length; ///< Samples per window, 1 to kMaxWindowLength.
    std::size_t hop;    ///< Samples between the starts of two windows, 1 to length.
};

/// Information delivered with each window.
struct WindowInfo
{
    std::uint32_t first_seq;    ///< Sequence number of the first sample of the window.
    std::uint32_t lost_samples; ///< Samples missing inside the window.
    std::uint64_t end_us;       ///< End of the window, in µs, time base of the clock port.

    /// @return True when samples are missing inside the window.
    [[nodiscard]] bool degraded() const
    {
        return lost_samples != 0;
    }
};

/// Configuration of Acquisition::start().
struct AcquisitionConfig
{
    SensorConfig sensor;           ///< Passed to the sensor port; its rate also times the windows.
    WindowConfig window;           ///< Window shape.
    std::uint32_t silence_periods; ///< Sample periods without any sample before the sensor is
                                   ///< reported silent; at least 1.
};

} // namespace ef::core

#endif /* CORE_ACQUISITION_TYPES_HPP */

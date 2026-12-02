/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file recording.hpp
 * @brief Recorded dataset replayed by the replay sensor adapter.
 *
 * Recordings are built into the firmware as constant arrays, generated from the
 * dataset files (CSV + JSON) by scripts/recording_to_cpp.py.
 *
 * @relation(SW-RPL-001, scope=file)
 */

#ifndef ADAPTERS_REPLAY_RECORDING_HPP
#define ADAPTERS_REPLAY_RECORDING_HPP

#include <cstdint>
#include <span>

#include "ports/sensor.hpp"

namespace ef::adapter::replay
{

/// A recorded dataset: its samples and the acquisition settings they were captured with.
struct Recording
{
    /// Samples in acquisition order, sequence numbers strictly increasing. Numbers missing
    /// between two samples are samples lost during the capture. Not owned: the data must
    /// outlive every replay that uses it.
    std::span<const Sample> samples;
    std::uint32_t frequency_hz; ///< Output data rate of the capture, in hertz.
    std::uint8_t range_g;       ///< Measurement range of the capture, in g.
};

} // namespace ef::adapter::replay

#endif /* ADAPTERS_REPLAY_RECORDING_HPP */

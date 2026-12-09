/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file buffered_sample.hpp
 * @brief Entry of the sample ring buffer: a sample and its segment marker.
 *
 * @relation(SW-ACQ-001, scope=file)
 */

#ifndef CORE_BUFFERED_SAMPLE_HPP
#define CORE_BUFFERED_SAMPLE_HPP

#include <cstdint>

#include "ports/sensor.hpp"

namespace ef::core
{

/// The fields of Sample, flat, plus the segment marker, which fits in the padding.
struct BufferedSample
{
    std::uint32_t seq_num;   ///< As in Sample.
    std::int16_t accel_x_mg; ///< As in Sample.
    std::int16_t accel_y_mg; ///< As in Sample.
    std::int16_t accel_z_mg; ///< As in Sample.
    bool segment_start;      ///< First sample of a segment: no window across it.
};

/// @return @p sample as a ring buffer entry, with its segment marker.
[[nodiscard]] constexpr BufferedSample to_buffered(const Sample& sample, bool segment_start)
{
    return BufferedSample{.seq_num = sample.seq_num,
                          .accel_x_mg = sample.accel_x_mg,
                          .accel_y_mg = sample.accel_y_mg,
                          .accel_z_mg = sample.accel_z_mg,
                          .segment_start = segment_start};
}

/// @return The sample of a ring buffer entry, without the marker.
[[nodiscard]] constexpr Sample to_sample(const BufferedSample& entry)
{
    return Sample{
        .seq_num = entry.seq_num,
        .accel_x_mg = entry.accel_x_mg,
        .accel_y_mg = entry.accel_y_mg,
        .accel_z_mg = entry.accel_z_mg,
    };
}

// BufferedSample copies the fields of Sample: adding a field to Sample must
// break the build here, so that BufferedSample is updated too.
inline constexpr bool kSampleHasFourFields = []
{
    [[maybe_unused]] auto [seq_num, accel_x_mg, accel_y_mg, accel_z_mg] = Sample{};
    return true;
}();

// The segment marker fits in the padding of Sample: it costs no memory.
static_assert(sizeof(BufferedSample) == sizeof(Sample),
              "BufferedSample grew: the segment marker no longer fits in the padding of Sample");

} // namespace ef::core

#endif /* CORE_BUFFERED_SAMPLE_HPP */

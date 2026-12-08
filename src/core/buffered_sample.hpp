#ifndef CORE_BUFFERED_SAMPLE_HPP
#define CORE_BUFFERED_SAMPLE_HPP

#include "ports/sensor.hpp"
#include <cstddef>

namespace ef::core
{

struct BufferedSample
{
    std::uint32_t seq_num;
    std::int16_t accel_x_mg;
    std::int16_t accel_y_mg;
    std::int16_t accel_z_mg;
    bool segment_start;
};
[[nodiscard]] constexpr BufferedSample to_buffered(const Sample& sample, bool segment_start)
{
    return BufferedSample{.seq_num = sample.seq_num,
                          .accel_x_mg = sample.accel_x_mg,
                          .accel_y_mg = sample.accel_y_mg,
                          .accel_z_mg = sample.accel_z_mg,
                          .segment_start = segment_start};
}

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

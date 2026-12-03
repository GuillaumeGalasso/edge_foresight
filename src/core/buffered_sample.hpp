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
[[nodiscard]] constexpr BufferedSample to_buffered(const Sample& sample, bool segment_start);
[[nodiscard]] constexpr Sample to_sample(const BufferedSample& entry);
// + les deux gardes de la note §5 (décomposition à 4 champs, sizeof égaux)

} // namespace ef::core

#endif /* CORE_BUFFERED_SAMPLE_HPP */

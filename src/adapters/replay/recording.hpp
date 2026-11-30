#ifndef ADAPTERS_REPLAY_RECORDING_HPP
#define ADAPTERS_REPLAY_RECORDING_HPP

#include <cstdint>
#include <span>

#include "ports/sensor.hpp"

namespace ef::adapter::replay
{
struct Recording
{
    std::span<const Sample> samples; // dans l'ordre, numéros de séquence croissants
    std::uint32_t frequency_hz;      // débit de l'enregistrement
    std::uint8_t range_g;            // plage de l'enregistrement
};
} // namespace ef::adapter::replay

#endif /* ADAPTERS_REPLAY_RECORDING_HPP */
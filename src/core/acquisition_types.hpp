#ifndef CORE_ACQUISITION_TYPES_HPP
#define CORE_ACQUISITION_TYPES_HPP

#include "buffered_sample.hpp"
#include "ports/sensor.hpp"
#include "ring_buffer.hpp"

namespace ef::core
{

inline constexpr std::size_t kRingCapacity = 4096;
inline constexpr std::size_t kMaxWindowLength = 2048;
// static_assert : kRingCapacity >= 2 * kMaxWindowLength

using SampleRing = RingBuffer<BufferedSample, kRingCapacity>;

enum class SensorFault : std::uint8_t
{
    None,
    IoError,
    Silent
};

struct CollectorCounters
{
    std::uint32_t sequence_gaps;  // échantillons manquants dans la numérotation
    std::uint32_t overflow_drops; // échantillons jetés, mémoire pleine
    std::uint32_t read_errors;    // lectures du capteur en échec
};

struct WindowConfig
{
    std::size_t length;
    std::size_t hop;
};

struct WindowInfo
{
    std::uint32_t first_seq;             // numéro du premier échantillon
    std::uint32_t lost_samples;          // échantillons manquants dans la fenêtre
    std::uint64_t end_us;                // fin de la fenêtre, en µs (base : port Clock)
    [[nodiscard]] bool degraded() const; // lost_samples != 0
};

struct AcquisitionConfig
{
    SensorConfig sensor;
    WindowConfig window;
};

} // namespace ef::core

#endif /* CORE_ACQUISITION_TYPES_HPP */
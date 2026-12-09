/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file windower.hpp
 * @brief Cuts the buffered samples into overlapping, timestamped windows.
 */

#ifndef CORE_WINDOWER_HPP
#define CORE_WINDOWER_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "core/acquisition_types.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/// Consumer side of the acquisition: the only one to read and discard from the
/// ring buffer.
class Windower
{
  public:
    explicit Windower(SampleRing& ring);
    Windower(const Windower&) = delete;
    Windower& operator=(const Windower&) = delete;

    Status start(WindowConfig config, std::uint32_t frequency_hz,
                 std::chrono::microseconds start_us);
    void stop();
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);
    [[nodiscard]] bool running() const;

  private:
    SampleRing& ring_;
    bool running_{false};
    WindowConfig config_{};
    std::uint32_t frequency_hz_{};
    std::chrono::microseconds start_us_{};
    bool reference_set_{false};
    std::uint32_t reference_seq_num_{};
};

} // namespace ef::core

#endif /* CORE_WINDOWER_HPP */

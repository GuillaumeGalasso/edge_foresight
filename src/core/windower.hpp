/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file windower.hpp
 * @brief Cuts the buffered samples into overlapping, timestamped windows.
 *
 * @relation(SW-ACQ-004, scope=file)
 * @relation(SW-ACQ-007, scope=file)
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

/**
 * @brief Consumer side of the acquisition: the only one to read and discard
 * from the ring buffer.
 *
 * Passive: does nothing between calls. Not copyable; the ring buffer must
 * outlive it.
 */
class Windower
{
  public:
    explicit Windower(SampleRing& ring);
    Windower(const Windower&) = delete;
    Windower& operator=(const Windower&) = delete;

    /**
     * @brief Checks the window shape, empties the ring buffer and takes a new
     * time reference: the first sample of the next window.
     * @param config Window shape. @param frequency_hz Sample rate, for the end time.
     * @param start_us Time origin: clock at the start of the acquisition.
     * @retval Ok Started.
     * @retval InvalidArgument Length out of 1..kMaxWindowLength, hop out of
     * 1..length, or rate 0; nothing changed.
     */
    Status start(WindowConfig config, std::uint32_t frequency_hz,
                 std::chrono::microseconds start_us);

    /// Stops: no window until the next start(). Can be called again.
    void stop();

    /**
     * @brief Delivers the next window when it is complete.
     *
     * Copies the window into @p window, fills @p info, then releases the hop:
     * the overlap stays for the next window. Nothing is consumed when no window
     * is delivered.
     * @param window Buffer of the caller, at least the window length.
     * @param info Information of the delivered window; untouched otherwise.
     * @param ready True when a window was delivered.
     * @retval Ok Window delivered, or not complete yet, or stopped (@p ready false).
     * @retval InvalidArgument @p window smaller than the window length.
     */
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);

    /// @return True between a successful start() and stop().
    [[nodiscard]] bool running() const;

  private:
    SampleRing& ring_;                     ///< Not owned; read and discarded from only.
    bool running_{false};                  ///< Between a successful start() and stop().
    WindowConfig config_{};                ///< Window shape of this run.
    std::uint32_t frequency_hz_{};         ///< Sample rate of this run.
    std::chrono::microseconds start_us_{}; ///< Time origin of this run.
    bool reference_set_{false};            ///< False until the first window of this run.
    std::uint32_t reference_seq_num_{};    ///< Number of the first sample of this run.
};

} // namespace ef::core

#endif /* CORE_WINDOWER_HPP */

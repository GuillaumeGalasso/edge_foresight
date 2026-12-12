/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_transport.hpp
 * @brief Transport adapter that prints the records on the console, one line
 * each.
 *
 * @relation(SW-TRN-001, scope=file)
 * @relation(SW-TCON-001, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_CONSOLE_TRANSPORT_HPP
#define ADAPTERS_ZEPHYR_CONSOLE_TRANSPORT_HPP

#include <cstddef>
#include <cstdint>
#include <span>

#include "adapters/zephyr/drop_oldest_queue.hpp"
#include "ports/detection.hpp"
#include "ports/health.hpp"
#include "ports/transport.hpp"

namespace ef::adapter::zephyr
{

/**
 * @brief Console transport: records queued by the producers, printed by the
 * consumer (the communication thread).
 *
 * Producers: any thread, through publish(); never blocks. Consumer: one
 * thread, through next_line() or flush(). One queue per record type; health
 * records come out first, so that a burst of detections never delays them.
 * The console is always reachable.
 */
class ConsoleTransport final : public Transport
{
  public:
    static constexpr std::size_t kDetectionQueueCapacity = 16; ///< 8 s of windows at 2 per second.
    static constexpr std::size_t kHealthQueueCapacity = 4;     ///< Health records waiting.

    ConsoleTransport() = default;

    /// @copydoc ef::Transport::publish(const Health&)
    void publish(const Health& system_health_status) override;

    /// @copydoc ef::Transport::publish(const Detection&)
    void publish(const Detection& detection_status) override;

    /// @return Always true: the console is always there.
    [[nodiscard]] bool connected() const override;

    /// @copydoc ef::Transport::dropped_count
    [[nodiscard]] std::uint32_t dropped_count() const override;

    /**
     * @brief Takes the next queued record, health first, and writes it as a line.
     * @param line Buffer of at least kLineBufferSize characters.
     * @return False when nothing is queued, or @p line is too small (nothing taken).
     */
    [[nodiscard]] bool next_line(std::span<char> line);

    /// Prints every queued record on the console, one line each.
    void flush();

  private:
    // Shared between the producers and the consumer: accessed with the interrupts locked only.
    DropOldestQueue<Detection, kDetectionQueueCapacity> detection_queue_{}; ///< Detections waiting.
    DropOldestQueue<Health, kHealthQueueCapacity> health_queue_{}; ///< Health records waiting.
    std::uint32_t detection_dropped_count_{}; ///< Detections dropped; saturates.
    std::uint32_t health_dropped_count_{};    ///< Health records dropped; saturates.
};

} // namespace ef::adapter::zephyr

#endif // ADAPTERS_ZEPHYR_CONSOLE_TRANSPORT_HPP

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_transport.hpp
 * @brief Fake of the transport port: keeps the records published, with a drop
 * count set by the test.
 */

#ifndef FAKES_FAKE_TRANSPORT_HPP
#define FAKES_FAKE_TRANSPORT_HPP

#include <cstddef>
#include <cstdint>

#include "ports/detection.hpp"
#include "ports/health.hpp"
#include "ports/transport.hpp"

namespace ef::test
{

/// Transport that keeps the last records published and counts them.
class FakeTransport final : public Transport
{
  public:
    FakeTransport() = default;

    /// @copydoc ef::Transport::publish(const Health&)
    void publish(const Health& system_health_status) override;

    /// @copydoc ef::Transport::publish(const Detection&)
    void publish(const Detection& detection_status) override;

    /// @copydoc ef::Transport::connected
    [[nodiscard]] bool connected() const override
    {
        return connected_;
    }

    /// @copydoc ef::Transport::dropped_count
    [[nodiscard]] std::uint32_t dropped_count() const override
    {
        return dropped_count_;
    }

    /// Sets what connected() returns.
    void set_connected(bool connected)
    {
        connected_ = connected;
    }

    /// Sets what dropped_count() returns, as if the transport had dropped records.
    void set_dropped_count(std::uint32_t count)
    {
        dropped_count_ = count;
    }

    /// @return Detection records published since construction or clear().
    [[nodiscard]] std::size_t detection_count() const
    {
        return detection_count_;
    }

    /// @return Health records published since construction or clear().
    [[nodiscard]] std::size_t health_count() const
    {
        return health_count_;
    }

    /// @return Last detection record; meaningful only when detection_count() > 0.
    [[nodiscard]] const Detection& last_detection() const
    {
        return last_detection_;
    }

    /// @return Last health record; meaningful only when health_count() > 0.
    [[nodiscard]] const Health& last_health() const
    {
        return last_health_;
    }

    /// Forgets the records published so far; keeps the settings.
    void clear();

  private:
    bool connected_{true};             ///< Returned by connected().
    std::uint32_t dropped_count_{0};   ///< Returned by dropped_count().
    std::size_t detection_count_{0};   ///< Detection records published.
    std::size_t health_count_{0};      ///< Health records published.
    Detection last_detection_{};       ///< Copy of the last detection record.
    Health last_health_{};             ///< Copy of the last health record.
};

} // namespace ef::test

#endif // FAKES_FAKE_TRANSPORT_HPP

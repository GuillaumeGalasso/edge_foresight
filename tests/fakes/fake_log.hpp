/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_log.hpp
 * @brief Fake of the log port: keeps what was logged, for the test to check.
 */

#ifndef FAKES_FAKE_LOG_HPP
#define FAKES_FAKE_LOG_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "ports/log.hpp"

namespace ef::test
{

/**
 * @brief Log that counts the messages by severity and keeps the last one.
 *
 * The module and the text of the last message are copied, truncated to
 * kMaxText characters, since the port only lends them for the call.
 * Never drops a message.
 *
 * Not thread-safe: tests drive it from one thread.
 */
class FakeLog final : public Log
{
  public:
    /// Longest module name or message text kept; longer ones are truncated.
    static constexpr std::size_t kMaxText = 96;

    FakeLog() = default;

    /// @copydoc ef::Log::log
    void log(Severity severity, std::string_view module, std::string_view message) override;

    /// @copydoc ef::Log::dropped_count
    [[nodiscard]] std::uint32_t dropped_count() const override
    {
        return dropped_count_;
    }

    /// Sets what dropped_count() returns, as if the log had dropped messages.
    void set_dropped_count(std::uint32_t count)
    {
        dropped_count_ = count;
    }

    /// @return Number of messages logged with @p severity since construction or clear().
    [[nodiscard]] std::size_t count(Severity severity) const;

    /// @return Number of messages logged since construction or clear().
    [[nodiscard]] std::size_t total() const;

    /// @return Severity of the last message; meaningful only when total() > 0.
    [[nodiscard]] Severity last_severity() const
    {
        return last_severity_;
    }

    /// @return Module of the last message, truncated to kMaxText characters.
    [[nodiscard]] std::string_view last_module() const;

    /// @return Text of the last message, truncated to kMaxText characters.
    [[nodiscard]] std::string_view last_message() const;

    /// Forgets every message logged so far.
    void clear();

  private:
    static constexpr std::size_t kSeverities = 4; ///< Values of ef::Severity.

    std::array<std::size_t, kSeverities> counts_{}; ///< Messages per severity.
    Severity last_severity_{Severity::Debug};       ///< Severity of the last message.
    std::array<char, kMaxText> last_module_{};      ///< Copy of the last module name.
    std::size_t last_module_size_{0};               ///< Characters used in last_module_.
    std::array<char, kMaxText> last_message_{};     ///< Copy of the last message text.
    std::size_t last_message_size_{0};              ///< Characters used in last_message_.
    std::uint32_t dropped_count_{0};                ///< Returned by dropped_count().
};

} // namespace ef::test

#endif // FAKES_FAKE_LOG_HPP

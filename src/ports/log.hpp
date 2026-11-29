/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Log port: destination of the log messages of the core.
 *
 * @relation(SW-LOG-001, scope=file)
 */

#ifndef PORTS_LOG_HPP
#define PORTS_LOG_HPP

#include <cstdint>
#include <string_view>

namespace ef
{

/// Severity of a log message, from the most to the least critical.
enum class Severity : std::uint8_t
{
    Error,   ///< An operation failed.
    Warning, ///< An abnormal situation, handled without failure.
    Info,    ///< A normal and notable event: start-up, state change.
    Debug,   ///< A detail useful only for debugging.
};

/**
 * @brief Destination of log messages.
 *
 * Safe to call from any thread. Not copyable.
 */
class Log
{
  public:
    Log(const Log&) = delete;
    Log& operator=(const Log&) = delete;

    /**
     * @brief Write a log message.
     *
     * Never blocks: if the message cannot be stored, it is dropped and
     * counted (see dropped_count()).
     * @p module and @p message are only valid during the call; the adapter
     * copies them if it keeps them.
     *
     * @param[in] severity Severity of the message.
     * @param[in] module   Name of the calling module.
     * @param[in] message  Text of the message.
     */
    virtual void log(Severity severity, std::string_view module, std::string_view message) = 0;

    /**
     * @brief Number of messages dropped since start.
     *
     * Returns immediately. The count never decreases.
     *
     * @return Number of dropped messages.
     */
    [[nodiscard]] virtual std::uint32_t dropped_count() const = 0;

  protected:
    Log() = default;
    ~Log() = default;
};

} // namespace ef

#endif /* PORTS_LOG_HPP */
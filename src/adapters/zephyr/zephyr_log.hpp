/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyr_log.hpp
 * @brief Log adapter on the Zephyr logging service.
 *
 * @relation(SW-LOGA-001, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_ZEPHYR_LOG_HPP
#define ADAPTERS_ZEPHYR_ZEPHYR_LOG_HPP

#include <cstdint>
#include <string_view>

#include "ports/log.hpp"

namespace ef::adapter::zephyr
{

/**
 * @brief Log port implemented on the Zephyr logging service.
 *
 * Every message of the core goes to one RTOS log module, "ef", as
 * "<module>: <message>", at the RTOS level matching its severity. The module
 * and the message are copied into bounded buffers before being handed to the
 * RTOS, so they need not be null-terminated; longer texts are truncated, not
 * dropped.
 *
 * Needs the deferred logging mode (CONFIG_LOG_MODE_DEFERRED), so that logging
 * never blocks. Messages dropped by the logging service, when its buffer is
 * full, are counted through a log backend that receives its drop notifications.
 *
 * Thread-safe: may be called from any thread. Single instance: the logging
 * service and the drop counter are shared by the whole firmware.
 */
class ZephyrLog final : public Log
{
  public:
    ZephyrLog() = default;

    /**
     * @brief Writes a message through the RTOS logging service, without blocking.
     * @param[in] severity Severity, mapped to the RTOS level of the same name.
     * @param[in] module   Name of the calling core module; truncated if too long.
     * @param[in] message  Text of the message; truncated if too long.
     * @relation(SW-LOGA-001, scope=function)
     */
    void log(Severity severity, std::string_view module, std::string_view message) override;

    /**
     * @brief Number of messages dropped by the logging service since start-up.
     * @return Count of dropped messages; never decreases.
     * @relation(SW-LOGA-001, scope=function)
     */
    [[nodiscard]] std::uint32_t dropped_count() const override;
};

} // namespace ef::adapter::zephyr

#endif // ADAPTERS_ZEPHYR_ZEPHYR_LOG_HPP
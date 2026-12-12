/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyr_log.cpp
 * @brief Log adapter on the Zephyr logging service.
 */

#include "adapters/zephyr/zephyr_log.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <zephyr/logging/log.h>
#include <zephyr/logging/log_backend.h>

// One RTOS log module for the whole core; its threshold follows the build
// configuration (development or production).
LOG_MODULE_REGISTER(ef, CONFIG_LOG_DEFAULT_LEVEL);

namespace
{

/// Longest "<module>: <message>" line handed to the RTOS; longer lines are truncated.
constexpr std::size_t kLineBufferSize = 160;

/// Messages dropped by the logging service since start-up.
std::atomic<std::uint32_t> log_dropped_messages{0};

// Log backend that only counts drops. The logging service notifies every
// backend of the messages it dropped; this one ignores the messages themselves
// (the console backend prints them) and adds up the drop notifications.

void process(const struct log_backend* const, union log_msg_generic*) {}

void dropped(const struct log_backend* const, std::uint32_t cnt)
{
    log_dropped_messages += cnt;
}

void panic(const struct log_backend* const) {}

const struct log_backend_api drop_counter_api = {
    .process = process,
    .dropped = dropped,
    .panic = panic,
};

} // namespace

// Registered at start-up, at global scope as the RTOS macro requires.
LOG_BACKEND_DEFINE(ef_log_drop_counter, drop_counter_api, true);

namespace ef::adapter::zephyr
{

void ZephyrLog::log(Severity severity, std::string_view module, std::string_view message)
{
    // The views need not be null-terminated: format them with a bounded length
    // into a null-terminated line, which the deferred logging service can copy.
    std::array<char, kLineBufferSize> line{};
    std::snprintf(line.data(), line.size(), "%.*s: %.*s", static_cast<int>(module.size()),
                  module.data(), static_cast<int>(message.size()), message.data());

    // No default: the compiler reports any severity left unhandled.
    switch (severity)
    {
        case Severity::Error:
            LOG_ERR("%s", line.data());
            break;
        case Severity::Warning:
            LOG_WRN("%s", line.data());
            break;
        case Severity::Info:
            LOG_INF("%s", line.data());
            break;
        case Severity::Debug:
            LOG_DBG("%s", line.data());
            break;
    }
}

std::uint32_t ZephyrLog::dropped_count() const
{
    return log_dropped_messages;
}

} // namespace ef::adapter::zephyr

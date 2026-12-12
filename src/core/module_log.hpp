/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file module_log.hpp
 * @brief Log of one module of the core: every message carries the module name.
 *
 * @relation(SW-LOG-001, scope=file)
 */

#ifndef CORE_MODULE_LOG_HPP
#define CORE_MODULE_LOG_HPP

#include <cstdint>
#include <string_view>

#include "ports/log.hpp"

namespace ef::core
{

/// Modules of the core that log.
enum class LogModule : std::uint8_t
{
    Acquisition,
    App
};

/// @return Name of @p module, as it appears in the log.
[[nodiscard]] constexpr std::string_view module_name(LogModule module)
{
    switch (module)
    {
        case LogModule::Acquisition:
            return "acquisition";
        case LogModule::App:
            return "app";
    }
    return "unknown";
}

/**
 * @brief Relay to the log port that tags each message with its module.
 *
 * Holds only a reference to the log port, which must outlive it. Not copyable.
 */
class ModuleLog
{
  public:
    ModuleLog(const ModuleLog&) = delete;
    ModuleLog& operator=(const ModuleLog&) = delete;

    /// @param log Log port the messages go to. @param module Name put on every message.
    ModuleLog(Log& log, LogModule module);

    void error(std::string_view message);   ///< An operation failed.
    void warning(std::string_view message); ///< An abnormal situation, handled.
    void info(std::string_view message);    ///< A normal, notable event.
    void debug(std::string_view message);   ///< A detail for debugging.

  private:
    Log& log_;         ///< Log port, not owned.
    LogModule module_; ///< Module put on every message.
};

} // namespace ef::core

#endif /* CORE_MODULE_LOG_HPP */

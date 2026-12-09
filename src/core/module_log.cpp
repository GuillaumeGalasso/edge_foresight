/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file module_log.cpp
 * @brief Log of one module of the core.
 */

#include "core/module_log.hpp"

namespace ef::core
{

ModuleLog::ModuleLog(Log& log, LogModule module) : log_(log), module_(module) {}

void ModuleLog::error(std::string_view message)
{
    log_.log(Severity::Error, module_name(module_), message);
}

void ModuleLog::warning(std::string_view message)
{
    log_.log(Severity::Warning, module_name(module_), message);
}

void ModuleLog::info(std::string_view message)
{
    log_.log(Severity::Info, module_name(module_), message);
}

void ModuleLog::debug(std::string_view message)
{
    log_.log(Severity::Debug, module_name(module_), message);
}

} // namespace ef::core
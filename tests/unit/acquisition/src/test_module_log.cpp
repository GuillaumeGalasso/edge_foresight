/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_module_log.cpp
 * @brief Unit tests of the module log of the core: every message carries the
 *        name of its module and the right severity.
 */

#include <type_traits>

#include <zephyr/ztest.h>

#include "core/module_log.hpp"
#include "fakes/fake_log.hpp"
#include "ports/log.hpp"

using ef::Severity;
using ef::core::LogModule;
using ef::core::module_name;
using ef::core::ModuleLog;
using ef::test::FakeLog;

// Holds a reference to the log port: not copyable.
static_assert(!std::is_copy_constructible_v<ModuleLog>);
static_assert(!std::is_copy_assignable_v<ModuleLog>);

ZTEST_SUITE(module_log, nullptr, nullptr, nullptr, nullptr, nullptr);

ZTEST(module_log, test_acquisition_module_is_named_acquisition)
{
    zassert_true(module_name(LogModule::Acquisition) == "acquisition");
}

ZTEST(module_log, test_app_module_is_named_app)
{
    zassert_true(module_name(LogModule::App) == "app");
}

ZTEST(module_log, test_messages_carry_the_module_name_and_text)
{
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};

    module_log.warning("ring buffer full");

    zassert_equal(log.total(), 1U);
    zassert_true(log.last_module() == "acquisition");
    zassert_true(log.last_message() == "ring buffer full");
}

ZTEST(module_log, test_each_function_logs_with_its_severity)
{
    FakeLog log;
    ModuleLog module_log{log, LogModule::Acquisition};

    module_log.error("e");
    module_log.warning("w");
    module_log.info("i");
    module_log.debug("d");

    zassert_equal(log.count(Severity::Error), 1U);
    zassert_equal(log.count(Severity::Warning), 1U);
    zassert_equal(log.count(Severity::Info), 1U);
    zassert_equal(log.count(Severity::Debug), 1U);
}

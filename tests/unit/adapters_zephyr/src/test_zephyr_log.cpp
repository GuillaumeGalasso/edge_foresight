/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_zephyr_log.cpp
 * @brief Tests of the Zephyr log adapter, on the real logging service.
 *
 * A capture backend, registered next to the console backend, records the last
 * message the logging service delivers: its level and its formatted text.
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/cbprintf.h>
#include <zephyr/ztest.h>

#include "adapters/zephyr/zephyr_log.hpp"
#include "ports/log.hpp"

using ef::Severity;
using ef::adapter::zephyr::ZephyrLog;

namespace
{

/// Last message delivered by the logging service.
struct Captured
{
    std::array<char, 256> text{};
    std::size_t length{0};
    std::uint8_t level{0};
    std::uint32_t messages{0};
};

Captured captured;

int append(int character, void*)
{
    if (captured.length < captured.text.size() - 1)
    {
        captured.text[captured.length++] = static_cast<char>(character);
    }
    return character;
}

void capture_process(const struct log_backend* const, union log_msg_generic* msg)
{
    // Only the messages of the log adapter's module, not those of the RTOS.
    const char* source = log_source_name_get(log_msg_get_domain(&msg->log),
                                             log_source_id(log_msg_get_source(&msg->log)));
    if (source == nullptr || std::strcmp(source, "ef") != 0)
    {
        return;
    }
    captured.level = log_msg_get_level(&msg->log);
    std::size_t package_length = 0;
    std::uint8_t* package = log_msg_get_package(&msg->log, &package_length);
    captured.length = 0;
    cbpprintf(append, nullptr, package);
    captured.text[captured.length] = '\0';
    ++captured.messages;
}

void capture_panic(const struct log_backend* const) {}

const struct log_backend_api capture_api = {
    .process = capture_process,
    .panic = capture_panic,
};

/// Lets the deferred logging thread deliver every pending message.
void wait_for_delivery()
{
    do
    {
        k_sleep(K_MSEC(10));
    } while (log_data_pending());
}

/// Starts each test with no pending message and an empty capture.
void before_each(void*)
{
    wait_for_delivery();
    captured = Captured{};
}

std::string_view captured_text()
{
    return {captured.text.data(), captured.length};
}

} // namespace

LOG_BACKEND_DEFINE(ef_test_log_capture, capture_api, true);

ZTEST_SUITE(zephyr_log, nullptr, nullptr, before_each, nullptr, nullptr);

/// @relation(SW-LOGA-001, scope=function)
ZTEST(zephyr_log, test_message_carries_module_and_text)
{
    ZephyrLog log;

    log.log(Severity::Info, "acquisition", "window ready");
    wait_for_delivery();

    zassert_true(captured_text() == "acquisition: window ready", "got '%s'", captured.text.data());
}

/// @relation(SW-LOGA-001, scope=function)
ZTEST(zephyr_log, test_each_severity_maps_to_the_same_rtos_level)
{
    ZephyrLog log;
    const struct
    {
        Severity severity;
        std::uint8_t level;
    } cases[] = {
        {Severity::Error, LOG_LEVEL_ERR},
        {Severity::Warning, LOG_LEVEL_WRN},
        {Severity::Info, LOG_LEVEL_INF},
        {Severity::Debug, LOG_LEVEL_DBG},
    };

    for (const auto& c : cases)
    {
        log.log(c.severity, "health", "check");
        wait_for_delivery();
        zassert_equal(captured.level, c.level);
    }
}

ZTEST(zephyr_log, test_views_without_terminator_are_cut_at_their_length)
{
    ZephyrLog log;
    // Views on the start of longer buffers: no null character after them.
    const std::string_view module{"healthXYZ", 6};
    const std::string_view message{"sensor lostXYZ", 11};

    log.log(Severity::Warning, module, message);
    wait_for_delivery();

    zassert_true(captured_text() == "health: sensor lost", "got '%s'", captured.text.data());
}

ZTEST(zephyr_log, test_long_message_is_truncated_not_dropped)
{
    ZephyrLog log;
    std::array<char, 400> long_message{};
    long_message.fill('a');

    log.log(Severity::Info, "results", {long_message.data(), long_message.size()});
    wait_for_delivery();

    zassert_equal(captured.messages, 1U);
    zassert_true(captured.length > 0 && captured.length < long_message.size());
}

/// @relation(SW-LOGA-001, scope=function)
ZTEST(zephyr_log, test_messages_dropped_by_the_service_are_counted)
{
    ZephyrLog log;
    const std::uint32_t before = log.dropped_count();

    // A burst far larger than the log buffer, without letting the logging thread run.
    for (int i = 0; i < 500; ++i)
    {
        log.log(Severity::Info, "acquisition", "burst message that fills the buffer");
    }
    wait_for_delivery();

    zassert_true(log.dropped_count() > before, "no drop counted");
}

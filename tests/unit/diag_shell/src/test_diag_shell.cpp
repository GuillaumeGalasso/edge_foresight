/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_diag_shell.cpp
 * @brief Unit tests of the diagnostic commands, through the dummy shell backend:
 *        before the attachment, status, counters, recovery and its wait for the
 *        acquisition thread.
 */

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>
#include <zephyr/ztest.h>

#include "adapters/zephyr/console_format.hpp"
#include "adapters/zephyr/diag_shell.hpp"
#include "core/acquisition_types.hpp"
#include "core/application.hpp"
#include "core/health_monitor.hpp"
#include "fakes/fake_clock.hpp"
#include "fakes/fake_log.hpp"
#include "fakes/fake_sensor.hpp"
#include "fakes/fake_transport.hpp"
#include "ports/operating_state.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

using ef::OperatingState;
using ef::SensorConfig;
using ef::Status;
using ef::adapter::zephyr::diag_shell_attach;
using ef::adapter::zephyr::format_health;
using ef::adapter::zephyr::kLineBufferSize;
using ef::core::Application;
using ef::core::ApplicationConfig;
using ef::core::HealthMonitor;
using ef::test::FakeClock;
using ef::test::FakeLog;
using ef::test::FakeSensor;
using ef::test::FakeTransport;

namespace
{

constexpr ApplicationConfig kConfig{
    .acquisition = {.sensor = SensorConfig{.frequency_hz = 1'000, .range_g = 2},
                    .window = {.length = 1'024, .hop = 512},
                    .silence_periods = 100},
    .threshold_mg = 20.0F};

constexpr const char* kVersion = "1.2.3";

/// The ports, the application and the health component of one test; too large for a test stack.
struct Rig
{
    FakeSensor sensor;
    FakeClock clock;
    FakeLog log;
    FakeTransport transport;
    Application app{sensor, clock, log, transport};
    HealthMonitor monitor{clock, log, transport};
};

/// Runs @p command on the dummy backend and returns what it printed, without the line ends
/// around it; empty if the command failed.
const char* run(const char* command)
{
    const struct shell* sh = shell_backend_dummy_get_ptr();
    shell_backend_dummy_clear_output(sh);

    if (shell_execute_cmd(sh, command) != 0)
    {
        return "";
    }

    std::size_t size = 0;
    const char* output = shell_backend_dummy_get_output(sh, &size);

    static std::array<char, CONFIG_SHELL_BACKEND_DUMMY_BUF_SIZE + 1> text;
    const char* begin = output;
    const char* end = output + size;
    while ((begin < end) && ((*begin == '\r') || (*begin == '\n')))
    {
        ++begin;
    }
    while ((end > begin) && ((end[-1] == '\r') || (end[-1] == '\n')))
    {
        --end;
    }
    const auto length = static_cast<std::size_t>(end - begin);
    std::memcpy(text.data(), begin, length);
    text[length] = '\0';
    return text.data();
}

// ---- Acquisition thread of the recovery tests: acquire() every 5 ms until stopped ----

K_THREAD_STACK_DEFINE(acquisition_stack, 4096);
struct k_thread acquisition_thread;
std::atomic<bool> acquisition_runs{false};

void acquisition_entry(void* p1, void* /*p2*/, void* /*p3*/)
{
    auto* app = static_cast<Application*>(p1);
    while (acquisition_runs.load(std::memory_order_acquire))
    {
        app->acquire();
        k_msleep(5);
    }
}

void start_acquisition_thread(Application& app)
{
    acquisition_runs.store(true, std::memory_order_release);
    (void)k_thread_create(&acquisition_thread, acquisition_stack,
                          K_THREAD_STACK_SIZEOF(acquisition_stack), acquisition_entry, &app,
                          nullptr, nullptr, K_PRIO_PREEMPT(2), 0, K_NO_WAIT);
}

void stop_acquisition_thread()
{
    acquisition_runs.store(false, std::memory_order_release);
    (void)k_thread_join(&acquisition_thread, K_FOREVER);
}

/// Setup of both suites: the shell thread starts after the test thread; a command run before it
/// is ready prints nothing.
void* wait_for_the_shell()
{
    const struct shell* sh = shell_backend_dummy_get_ptr();
    for (int waited_ms = 0; (waited_ms < 1'000) && !shell_ready(sh); ++waited_ms)
    {
        k_msleep(1);
    }
    zassert_true(shell_ready(sh), "the dummy shell backend never became ready");
    return nullptr;
}

} // namespace

// The suites run in the order of their names: this one, before any attachment, runs first.
ZTEST_SUITE(diag_shell_before_attach, nullptr, wait_for_the_shell, nullptr, nullptr, nullptr);

/// @relation(SW-DIAG-001, scope=function)
ZTEST(diag_shell_before_attach, test_commands_answer_not_ready)
{
    zassert_str_equal(run("ef status"), "not ready");
    zassert_str_equal(run("ef counters"), "not ready");
    zassert_str_equal(run("ef recover"), "not ready");
}

ZTEST_SUITE(diag_shell_commands, nullptr, wait_for_the_shell, nullptr, nullptr, nullptr);

/// @relation(SW-DIAG-001, scope=function)
ZTEST(diag_shell_commands, test_status_gives_version_state_cause_and_uptime)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(std::chrono::seconds{5}), Status::Ok);
    diag_shell_attach(rig.app, rig.monitor, kVersion);

    zassert_str_equal(run("ef status"),
                      "status version=1.2.3 state=running cause=\"startup succeeded\" "
                      "uptime_us=5000000");
}

/// @relation(SW-DIAG-001, scope=function)
/// @relation(SW-APP-003, scope=function)
ZTEST(diag_shell_commands, test_status_in_fault_gives_the_cause)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    diag_shell_attach(rig.app, rig.monitor, kVersion);

    zassert_str_equal(run("ef status"),
                      "status version=1.2.3 state=fault cause=\"sensor start failed\" "
                      "uptime_us=0");
}

/// @relation(SW-DIAG-002, scope=function)
ZTEST(diag_shell_commands, test_counters_is_the_health_record_line)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    zassert_equal(rig.clock.advance(std::chrono::seconds{3}), Status::Ok);
    rig.log.set_dropped_count(4);
    diag_shell_attach(rig.app, rig.monitor, kVersion);

    static std::array<char, kLineBufferSize> expected;
    (void)format_health(rig.monitor.record(rig.app.status()), expected);

    zassert_str_equal(run("ef counters"), expected.data());
    zassert_equal(rig.transport.health_count(), 0U, "the command published a record");
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(diag_shell_commands, test_recover_outside_fault_is_refused_without_request)
{
    static Rig rig;
    zassert_equal(rig.app.start(kConfig), Status::Ok);
    diag_shell_attach(rig.app, rig.monitor, kVersion);

    zassert_str_equal(run("ef recover"), "recover refused state=running");

    rig.app.acquire();
    zassert_equal(rig.app.recovery_requests_handled(), 0U, "a recovery was requested");
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(diag_shell_commands, test_recover_waits_for_the_acquisition_thread)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    diag_shell_attach(rig.app, rig.monitor, kVersion);
    start_acquisition_thread(rig.app);

    const char* output = run("ef recover");

    stop_acquisition_thread();
    zassert_str_equal(output, "recover state=running cause=\"startup succeeded\"");
    zassert_equal(rig.app.state(), OperatingState::Running);
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(diag_shell_commands, test_recover_that_fails_reports_the_fault)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    rig.sensor.fail_next_start(Status::IoError);
    diag_shell_attach(rig.app, rig.monitor, kVersion);
    start_acquisition_thread(rig.app);

    const char* output = run("ef recover");

    stop_acquisition_thread();
    zassert_str_equal(output, "recover state=fault cause=\"sensor start failed\"");
}

/// @relation(SW-DIAG-003, scope=function)
ZTEST(diag_shell_commands, test_recover_without_acquisition_thread_times_out)
{
    static Rig rig;
    rig.sensor.fail_next_start(Status::IoError);
    zassert_equal(rig.app.start(kConfig), Status::IoError);
    diag_shell_attach(rig.app, rig.monitor, kVersion);

    const std::int64_t start_ms = k_uptime_get();
    zassert_str_equal(run("ef recover"), "recover timeout");

    zassert_true(k_uptime_get() - start_ms >= ef::adapter::zephyr::kRecoverTimeoutMs,
                 "gave up before the time-out");
    zassert_equal(rig.app.state(), OperatingState::Fault);
}

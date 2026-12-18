/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Diagnostic commands of the Zephyr shell: status, counters, recovery.
 */

#include "adapters/zephyr/diag_shell.hpp"
#include "adapters/zephyr/console_format.hpp"

#include <cstddef>

#include <zephyr/shell/shell.h>

namespace
{

ef::core::Application* g_app_ptr = nullptr;
const ef::core::HealthMonitor* g_health_ptr = nullptr;
const char* g_version_string = nullptr;
std::atomic<bool> shell_attatched = false;

} // namespace

namespace ef::adapter::zephyr
{

// TODO: ton code (ticket 14, step 3). The commands are registered (end of the file) so that the
// tests build and find them; their bodies, and diag_shell_attach(), are yours.

void diag_shell_attach(core::Application& app, const core::HealthMonitor& monitor,
                       const char* version)
{
    g_app_ptr = &app;
    g_health_ptr = &monitor;
    g_version_string = version;

    shell_attatched.store(true, std::memory_order_release);
}

namespace
{

/// `ef status` (SW-DIAG-001).
int cmd_status(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)argc;
    (void)argv;

    if (shell_attatched.load(std::memory_order_acquire))
    {

        const Health health = g_health_ptr->record(g_app_ptr->status());

        shell_print(sh, "status version=%s state=%s cause=\"%s\" uptime_us=%llu", g_version_string,
                    state_name(g_app_ptr->state()), event_name(g_app_ptr->last_event()),
                    static_cast<unsigned long long>(health.uptime_us));
    }
    else
    {
        shell_print(sh, "not ready");
    }

    return 0;
}

/// `ef counters` (SW-DIAG-002).
int cmd_counters(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)argc;
    (void)argv;

    std::int8_t status = 0;

    if (shell_attatched.load(std::memory_order_acquire))
    {

        std::array<char, kLineBufferSize> line{};

        const Health health = g_health_ptr->record(g_app_ptr->status());
        const bool res = (format_health(health, line) > 0);

        if (res)
        {
            shell_print(sh, "%s", line.data());
        }
        else
        {
            shell_error(sh, "counters: the health line does not fit");
            status = -ENOSPC;
        }
    }
    else
    {
        shell_print(sh, "not ready");
    }

    return status;
}

/// `ef recover` (SW-DIAG-003).
int cmd_recover(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)argc;
    (void)argv;

    if (shell_attatched.load(std::memory_order_acquire))
    {
        if (g_app_ptr->state() == OperatingState::Fault)
        {
            // get current recovery requests handled before recovery request
            std::uint32_t nb_reqs = g_app_ptr->recovery_requests_handled();

            // get current uptime
            std::int64_t start_time_ms = k_uptime_get();
            // request recovery
            g_app_ptr->request_recovery();

            // active wait until efective or timeout
            while (((start_time_ms + kRecoverTimeoutMs) > k_uptime_get()) &&
                   (g_app_ptr->recovery_requests_handled() == nb_reqs))
            {
                k_msleep(10);
            }

            if (g_app_ptr->recovery_requests_handled() != nb_reqs)
            {
                shell_print(sh, "recover state=%s cause=\"%s\"", state_name(g_app_ptr->state()),
                            event_name(g_app_ptr->last_event()));
            }
            else
            {
                shell_print(sh, "recover timeout");
            }
        }
        else
        {
            shell_print(sh, "recover refused state=%s", state_name(g_app_ptr->state()));
        }
    }
    else
    {
        shell_print(sh, "not ready");
    }

    return 0;
}

} // namespace

} // namespace ef::adapter::zephyr

// Registration: in the same file as diag_shell_attach(), which the composition root calls, so
// that the linker keeps this file, and the commands with it, from the static library.
SHELL_STATIC_SUBCMD_SET_CREATE(
    ef_subcommands,
    SHELL_CMD(status, NULL, "Version, operating state with its cause, uptime.",
              ef::adapter::zephyr::cmd_status),
    SHELL_CMD(counters, NULL, "Health record at this instant.", ef::adapter::zephyr::cmd_counters),
    SHELL_CMD(recover, NULL, "Recovery from Fault.", ef::adapter::zephyr::cmd_recover),
    SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(ef, &ef_subcommands, "EdgeForesight diagnostic commands", NULL);

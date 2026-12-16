/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Diagnostic commands of the Zephyr shell: status, counters, recovery.
 */

#include "adapters/zephyr/diag_shell.hpp"

#include <cstddef>

#include <zephyr/shell/shell.h>

namespace ef::adapter::zephyr
{

// TODO: ton code (ticket 14, step 3). The commands are registered (end of the file) so that the
// tests build and find them; their bodies, and diag_shell_attach(), are yours.

void diag_shell_attach(core::Application& app, const core::HealthMonitor& monitor,
                       const char* version)
{
    (void)app;
    (void)monitor;
    (void)version;
}

namespace
{

/// `ef status` (SW-DIAG-001).
int cmd_status(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)sh;
    (void)argc;
    (void)argv;
    return 0;
}

/// `ef counters` (SW-DIAG-002).
int cmd_counters(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)sh;
    (void)argc;
    (void)argv;
    return 0;
}

/// `ef recover` (SW-DIAG-003).
int cmd_recover(const struct shell* sh, std::size_t argc, char** argv)
{
    (void)sh;
    (void)argc;
    (void)argv;
    return 0;
}

} // namespace

} // namespace ef::adapter::zephyr

// Registration: in the same file as diag_shell_attach(), which the composition root calls, so
// that the linker keeps this file, and the commands with it, from the static library.
SHELL_STATIC_SUBCMD_SET_CREATE(ef_subcommands,
                               SHELL_CMD(status, NULL,
                                         "Version, operating state with its cause, uptime.",
                                         ef::adapter::zephyr::cmd_status),
                               SHELL_CMD(counters, NULL, "Health record at this instant.",
                                         ef::adapter::zephyr::cmd_counters),
                               SHELL_CMD(recover, NULL, "Recovery from Fault.",
                                         ef::adapter::zephyr::cmd_recover),
                               SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(ef, &ef_subcommands, "EdgeForesight diagnostic commands", NULL);

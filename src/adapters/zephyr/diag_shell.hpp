/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Diagnostic commands of the Zephyr shell: status, counters, recovery.
 *
 * Development configuration only: built when CONFIG_SHELL is set, which prod.conf
 * clears (SW-DIAG-004).
 *
 * @relation(SW-DIAG-001, scope=file)
 * @relation(SW-DIAG-002, scope=file)
 * @relation(SW-DIAG-003, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_DIAG_SHELL_HPP
#define ADAPTERS_ZEPHYR_DIAG_SHELL_HPP

#include "core/application.hpp"
#include "core/health_monitor.hpp"

namespace ef::adapter::zephyr
{

/**
 * @brief Gives the diagnostic commands what they observe and command.
 *
 * The shell thread starts with the kernel, before main(): until this call,
 * every command prints `not ready`. Called by the composition root, before the
 * application starts. The objects are published to the shell thread at once:
 * a command sees all three or none. A later call replaces them, only while no
 * command runs (tests). The objects must outlive the shell (static storage).
 *
 * Commands, on the shell thread (lowest priority), one line each, machine
 * readable like the records of the console:
 *
 * - `ef status`: `status version=<version> state=<state> cause="<event>" uptime_us=<us>`.
 *   State as in the health record (console_format.hpp, state_name()); cause, the
 *   event of the last state change (core/state_machine.hpp, event_name());
 *   uptime, that of the health record at this instant.
 * - `ef counters`: the health record at this instant (HealthMonitor::record()),
 *   the same line as the periodic one.
 * - `ef recover`: outside Fault, `recover refused state=<state>`, nothing
 *   requested. In Fault, requests the recovery (Application::request_recovery())
 *   and waits until the acquisition thread has handled it, at most
 *   kRecoverTimeoutMs; then `recover state=<state> cause="<event>"`, or
 *   `recover timeout`.
 *
 * @param app Application: its status, its state, and the recovery request.
 * @param monitor Health component, for the record printed by `ef counters`.
 * @param version Firmware version, as printed at boot (app_version.h).
 */
void diag_shell_attach(core::Application& app, const core::HealthMonitor& monitor,
                       const char* version);

/// Longest wait of `ef recover` for the acquisition thread: many of its periods (10 ms).
inline constexpr int kRecoverTimeoutMs = 1'000;

} // namespace ef::adapter::zephyr

#endif /* ADAPTERS_ZEPHYR_DIAG_SHELL_HPP */

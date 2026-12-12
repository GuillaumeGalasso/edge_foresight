/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.cpp
 * @brief Composition root of the device firmware: builds the adapters and the
 * application, then runs the processing loop.
 *
 * @relation(SW-APP-001, scope=file)
 */

#include <zephyr/app_version.h>
#include <zephyr/sys/printk.h>
#include <zephyr/toolchain.h>

// TODO: ton code (ticket 11, step 5): build the adapters and the application, start it, then
// loop on step() and flush(). See TICKET.md.

int main(void)
{
    printk("Edge Foresight %s (%s) %s on %s.\n", APP_VERSION_STRING, STRINGIFY(APP_BUILD_VERSION),
           CONFIG_EF_BUILD_CONFIG_NAME, CONFIG_BOARD_TARGET);
    return 0;
}

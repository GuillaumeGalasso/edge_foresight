/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/app_version.h>
#include <zephyr/sys/printk.h>
#include <zephyr/toolchain.h>

int main(void)
{
    printk("Edge Foresight %s (%s) %s on %s.\n", 
            APP_VERSION_STRING, 
            STRINGIFY(APP_BUILD_VERSION), 
            CONFIG_EF_BUILD_CONFIG_NAME, 
            CONFIG_BOARD_TARGET);
	return 0; 
}

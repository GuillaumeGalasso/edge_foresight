/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Negative test of the core isolation (SW-PORT-003): compiled with the core
 * build rules, this file must fail to compile because the core cannot see
 * any RTOS header. Built only by scripts/check-core-isolation.sh.
 *
 * @relation(SW-PORT-003, scope=file)
 */

#include <zephyr/kernel.h>
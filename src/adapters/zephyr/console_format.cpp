/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_format.cpp
 * @brief Text lines of the console transport.
 */

#include "adapters/zephyr/console_format.hpp"

// TODO: ton code (ticket 10, step 4). These bodies only make the tests build.

namespace ef::adapter::zephyr
{

std::size_t format_detection(const Detection& record, std::span<char> line)
{
    return 0;
}

std::size_t format_health(const Health& record, std::span<char> line)
{
    return 0;
}

} // namespace ef::adapter::zephyr

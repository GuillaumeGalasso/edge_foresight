/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_transport.cpp
 * @brief Console transport.
 */

#include "adapters/zephyr/console_transport.hpp"

// TODO: ton code (ticket 10, step 5). These bodies only make the tests build.

namespace ef::adapter::zephyr
{

void ConsoleTransport::publish(const Health& system_health_status)
{
}

void ConsoleTransport::publish(const Detection& detection_status)
{
}

bool ConsoleTransport::connected() const
{
    return false;
}

std::uint32_t ConsoleTransport::dropped_count() const
{
    return 0;
}

bool ConsoleTransport::next_line(std::span<char> line)
{
    return false;
}

void ConsoleTransport::flush()
{
}

} // namespace ef::adapter::zephyr

/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_transport.cpp
 * @brief Console transport.
 */

#include <limits>

#include "adapters/zephyr/console_transport.hpp"
#include "console_format.hpp"

#include "zephyr/irq.h"

// TODO: ton code (ticket 10, step 5). These bodies only make the tests build.

namespace ef::adapter::zephyr
{

void ConsoleTransport::publish(const Health& system_health_status)
{
    const unsigned int key = irq_lock();

    const bool res = health_queue_.push(system_health_status);
    if (res && (health_dropped_count_ < std::numeric_limits<std::uint32_t>::max()))
    {
        health_dropped_count_++;
    }

    irq_unlock(key);
}

void ConsoleTransport::publish(const Detection& detection_status)
{
    const unsigned int key = irq_lock();

    const bool res = detection_queue_.push(detection_status);
    if (res && (detection_dropped_count_ < std::numeric_limits<std::uint32_t>::max()))
    {
        detection_dropped_count_++;
    }

    irq_unlock(key);
}

bool ConsoleTransport::connected() const
{
    return true;
}

std::uint32_t ConsoleTransport::dropped_count() const
{
    const unsigned int key = irq_lock();

    std::uint32_t count = std::numeric_limits<std::uint32_t>::max();
    if (detection_dropped_count_ <=
        (std::numeric_limits<std::uint32_t>::max() - health_dropped_count_))
    {
        count = detection_dropped_count_ + health_dropped_count_;
    }

    irq_unlock(key);

    return count;
}

bool ConsoleTransport::next_line(std::span<char> line)
{
    bool res = false;

    const unsigned int key = irq_lock();
    std::size_t length{};

    if ((line.size() >= kMaxLineLength) &&
        ((health_queue_.size() != 0) || (detection_queue_.size() != 0)))
    {
        if (health_queue_.size() != 0)
        {
            // pop a health item in first
            Health health_item{};
            res = health_queue_.pop(health_item);
            length = format_health(health_item, line);
        }
        else
        {
            // pop a detection item otherwise
            Detection detection_item{};
            res = detection_queue_.pop(detection_item);
            length = format_detection(detection_item, line);
        }

        if (length == 0)
        {
            res = false;
        }
    }

    irq_unlock(key);

    return res;
}

void ConsoleTransport::flush()
{
    std::array<char, kMaxLineLength> line{};
    bool res = false;

    do
    {
        res = next_line(line);
        if (res)
        {
            printk("%s\n", line.data());
        }
    } while (res);
}

} // namespace ef::adapter::zephyr

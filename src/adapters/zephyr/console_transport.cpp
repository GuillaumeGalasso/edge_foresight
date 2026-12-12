/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file console_transport.cpp
 * @brief Console transport.
 */

#include "adapters/zephyr/console_transport.hpp"

#include <array>
#include <cstdint>
#include <limits>

#include <zephyr/irq.h>
#include <zephyr/sys/printk.h>

#include "adapters/zephyr/console_format.hpp"

namespace
{

/// Record taken out of the queues by next_line().
enum class ItemToFormat : std::uint8_t
{
    None,
    Detection,
    Health,
};

} // namespace

namespace ef::adapter::zephyr
{

/// @relation(SW-TRN-001, scope=function)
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

/// @relation(SW-TRN-001, scope=function)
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

/// @relation(SW-TRN-002, scope=function)
bool ConsoleTransport::connected() const
{
    return true;
}

/// @relation(SW-TRN-001, scope=function)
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

/// @relation(SW-TCON-001, scope=function)
bool ConsoleTransport::next_line(std::span<char> line)
{
    bool res = false;
    Health health_item{};
    Detection detection_item{};
    ItemToFormat item_to_format = ItemToFormat::None;

    if (line.size() >= kLineBufferSize)
    {
        // Only the removal is locked; the line is formatted from the local copy.
        const unsigned int key = irq_lock();
        if (health_queue_.pop(health_item))
        {
            item_to_format = ItemToFormat::Health;
        }
        else if (detection_queue_.pop(detection_item))
        {
            item_to_format = ItemToFormat::Detection;
        }
        irq_unlock(key);

        switch (item_to_format)
        {
            case ItemToFormat::Health:
                res = (format_health(health_item, line) > 0);
                break;
            case ItemToFormat::Detection:
                res = (format_detection(detection_item, line) > 0);
                break;
            case ItemToFormat::None:
                break;
        }
    }

    return res;
}

/// @relation(SW-TCON-001, scope=function)
void ConsoleTransport::flush()
{
    std::array<char, kLineBufferSize> line{};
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

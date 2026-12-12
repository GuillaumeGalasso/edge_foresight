/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_console_transport.cpp
 * @brief Unit tests of the console transport: queueing, order, drop of the
 *        oldest record, drop count, lines, flush.
 */

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include <zephyr/ztest.h>

#include "adapters/zephyr/console_format.hpp"
#include "adapters/zephyr/console_transport.hpp"
#include "ports/detection.hpp"
#include "ports/health.hpp"

using ef::Decision;
using ef::Detection;
using ef::DetectorType;
using ef::Health;
using ef::OperatingState;
using ef::adapter::zephyr::ConsoleTransport;
using ef::adapter::zephyr::kLineBufferSize;

// Owns its queues: not copyable (the port already forbids it).
static_assert(!std::is_copy_constructible_v<ConsoleTransport>);

namespace
{

std::array<char, kLineBufferSize> line;

/// Detection record ending at @p end_us.
Detection detection(std::uint64_t end_us)
{
    return Detection{.window_end_us = end_us,
                     .score = 0.5F,
                     .detector = DetectorType::Reference,
                     .decision = Decision::Normal,
                     .model_version = {}};
}

/// Health record at @p uptime_us.
Health health(std::uint64_t uptime_us)
{
    Health record{};
    record.uptime_us = uptime_us;
    record.state = OperatingState::Running;
    return record;
}

/// True when the line taken by next_line() starts with @p prefix.
bool next_starts_with(ConsoleTransport& transport, std::string_view prefix)
{
    return transport.next_line(line) && std::string_view{line.data()}.starts_with(prefix);
}

} // namespace

ZTEST_SUITE(console_transport, nullptr, nullptr, nullptr, nullptr, nullptr);

/// @relation(SW-TRN-002, scope=function)
ZTEST(console_transport, test_console_is_always_connected)
{
    const ConsoleTransport transport;

    zassert_true(transport.connected());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_transport, test_nothing_queued_gives_no_line)
{
    ConsoleTransport transport;

    zassert_false(transport.next_line(line));
    zassert_equal(transport.dropped_count(), 0U);
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_transport, test_published_detection_comes_out_as_its_line)
{
    ConsoleTransport transport;

    transport.publish(detection(1'024'000));

    zassert_true(transport.next_line(line));
    zassert_true(std::string_view{line.data()}.starts_with("detection end_us=1024000 "), "got: %s",
                 line.data());
    zassert_false(transport.next_line(line), "the record came out twice");
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(console_transport, test_records_come_out_in_order)
{
    ConsoleTransport transport;
    transport.publish(detection(1));
    transport.publish(detection(2));
    transport.publish(detection(3));

    zassert_true(next_starts_with(transport, "detection end_us=1 "));
    zassert_true(next_starts_with(transport, "detection end_us=2 "));
    zassert_true(next_starts_with(transport, "detection end_us=3 "));
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(console_transport, test_health_comes_out_before_the_detections)
{
    ConsoleTransport transport;
    transport.publish(detection(1));
    transport.publish(health(2));

    zassert_true(next_starts_with(transport, "health uptime_us=2 "), "got: %s", line.data());
    zassert_true(next_starts_with(transport, "detection end_us=1 "), "got: %s", line.data());
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(console_transport, test_full_detection_queue_drops_the_oldest_and_counts)
{
    ConsoleTransport transport;
    constexpr std::uint64_t kCount = ConsoleTransport::kDetectionQueueCapacity + 3U;
    for (std::uint64_t end_us = 1; end_us <= kCount; ++end_us)
    {
        transport.publish(detection(end_us));
    }

    zassert_equal(transport.dropped_count(), 3U);
    // Records 1 to 3 were dropped: the first out is 4.
    zassert_true(next_starts_with(transport, "detection end_us=4 "), "got: %s", line.data());
}

/// @relation(SW-TRN-001, scope=function)
ZTEST(console_transport, test_full_health_queue_drops_the_oldest_and_counts)
{
    ConsoleTransport transport;
    constexpr std::uint64_t kCount = ConsoleTransport::kHealthQueueCapacity + 2U;
    for (std::uint64_t uptime_us = 1; uptime_us <= kCount; ++uptime_us)
    {
        transport.publish(health(uptime_us));
    }

    zassert_equal(transport.dropped_count(), 2U);
    zassert_true(next_starts_with(transport, "health uptime_us=3 "), "got: %s", line.data());
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_transport, test_line_too_small_takes_nothing)
{
    ConsoleTransport transport;
    transport.publish(detection(7));
    std::array<char, 16> small{};

    zassert_false(transport.next_line(small));

    zassert_true(next_starts_with(transport, "detection end_us=7 "), "the record was lost");
}

/// @relation(SW-TCON-001, scope=function)
ZTEST(console_transport, test_flush_empties_the_queues_and_keeps_the_count)
{
    ConsoleTransport transport;
    for (std::uint64_t end_us = 1; end_us <= ConsoleTransport::kDetectionQueueCapacity + 1U;
         ++end_us)
    {
        transport.publish(detection(end_us));
    }
    transport.publish(health(1));

    transport.flush();

    zassert_false(transport.next_line(line), "records left after flush");
    zassert_equal(transport.dropped_count(), 1U, "the drop count went back");
}

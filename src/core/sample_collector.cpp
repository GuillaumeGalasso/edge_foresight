/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file sample_collector.cpp
 * @brief Collection of the samples: read, sequence check, push or drop.
 */

#include "core/sample_collector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

#include "core/saturating.hpp"

namespace
{
/// A difference of numbers at or above 2^31 is a step back, not a loss.
constexpr std::uint32_t kMaxForwardGap = std::uint32_t{1} << 31;
} // namespace

namespace ef::core
{

SampleCollector::SampleCollector(Sensor& sensor, SampleRing& ring, ModuleLog& log)
    : sensor_(sensor), ring_(ring), log_(log)
{
}

/// @relation(SW-ACQ-001, scope=function)
Status SampleCollector::start(SensorConfig config)
{
    Status status = Status::IntegrityFailure;
    if (running_)
    {
        status = Status::InvalidArgument;
    }
    else
    {
        status = sensor_.start(config);
        if (status == Status::Ok)
        {
            running_ = true;
            first_sample_arrived_ = false;
            overflowing_ = false;
            fault_.store(SensorFault::None, std::memory_order_release);
        }
    }
    return status;
}
/// @relation(SW-ACQ-001, scope=function)
Status SampleCollector::stop()
{
    Status status = Status::Ok;

    if (running_)
    {
        status = sensor_.stop();
        running_ = false;
    }
    return status;
}
/// @relation(SW-ACQ-001, scope=function)
/// @relation(SW-ACQ-002, scope=function)
/// @relation(SW-ACQ-003, scope=function)
Status SampleCollector::collect()
{
    Status status = Status::InvalidArgument;
    std::array<Sample, kReadBatch> batch{};
    std::size_t nb_samples_read = 0;
    std::size_t nb_reads_per_collect = 0;

    if (!running_)
    {
        status = Status::Ok;
    }
    else
    {
        do
        {
            status = sensor_.read(batch, nb_samples_read);

            if (status != Status::Ok)
            {
                saturating_increment(read_errors_, 1);
                if (fault_.load(std::memory_order_acquire) == SensorFault::None)
                {
                    log_.error("Sensor read IoError");
                }
                fault_.store(SensorFault::IoError, std::memory_order_release);
                break;
            }
            else
            {
                // Increment the received samples counters
                // samples_received wraps (activity detection), samples_acquired saturates
                // (health). One writer: load then store, relaxed, like saturating_increment().
                const auto read = static_cast<std::uint32_t>(nb_samples_read);
                samples_received_.store(samples_received_.load(std::memory_order_relaxed) + read,
                                        std::memory_order_relaxed);
                saturating_increment(samples_acquired_, read);

                if (fault_.load(std::memory_order_acquire) != SensorFault::None)
                {
                    fault_.store(SensorFault::None, std::memory_order_release);
                    log_.info("Sensor read fault ends");
                }
            }

            /* Iterate over the samples */
            for (std::size_t cpt = 0; cpt < nb_samples_read; ++cpt)
            {
                bool segment_start = !first_sample_arrived_;
                first_sample_arrived_ = true;
                std::uint32_t seq_num = batch[cpt].seq_num;

                /* Sequence number coherency check */

                if (segment_start)
                {
                    last_received_seq_num_ = seq_num - 1;
                }

                std::uint32_t gap = seq_num - last_received_seq_num_;

                if ((gap > 1) && (gap < kMaxForwardGap))
                {
                    saturating_increment(sequence_gaps_, gap - 1);
                    saturating_increment(gap_events_, 1);
                }

                last_received_seq_num_ = seq_num;

                /* Add entry to ring buffer */
                BufferedSample buffered_sample = to_buffered(batch[cpt], segment_start);
                const bool pushed = ring_.push(buffered_sample);
                if (pushed)
                {
                    if (overflowing_)
                    {
                        overflowing_ = false;
                        log_.info("No more ring buffer overflow");
                    }
                }
                else
                {
                    saturating_increment(overflow_drops_, 1);
                    if (!overflowing_)
                    {
                        overflowing_ = true;
                        saturating_increment(overflow_episodes_, 1);
                        log_.warning("Ring buffer overflow");
                    }
                }
            }

            nb_reads_per_collect++;
        } while ((nb_samples_read == kReadBatch) && (nb_reads_per_collect < kMaxReadsPerCollect));
    }

    return status;
}
/// @relation(SW-ACQ-003, scope=function)
CollectorCounters SampleCollector::counters() const
{
    constexpr auto kOrder = std::memory_order_relaxed;
    return CollectorCounters{.sequence_gaps = sequence_gaps_.load(kOrder),
                             .overflow_drops = overflow_drops_.load(kOrder),
                             .read_errors = read_errors_.load(kOrder),
                             .samples_received = samples_received_.load(kOrder),
                             .samples_acquired = samples_acquired_.load(kOrder),
                             .gap_events = gap_events_.load(kOrder),
                             .overflow_episodes = overflow_episodes_.load(kOrder)};
}
SensorFault SampleCollector::fault() const
{
    return fault_.load(std::memory_order_acquire);
}

} // namespace ef::core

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
                counters_.read_errors++;
                if (fault_.load(std::memory_order_acquire) == SensorFault::None)
                {
                    log_.error("Sensor read IoError");
                }
                fault_.store(SensorFault::IoError, std::memory_order_release);
                break;
            }
            else
            {
                // Increment the received samples counter
                counters_.samples_received += nb_samples_read;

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
                    counters_.sequence_gaps += (gap - 1);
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
                    counters_.overflow_drops++;
                    if (!overflowing_)
                    {
                        overflowing_ = true;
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
    return counters_;
}
SensorFault SampleCollector::fault() const
{
    return fault_.load(std::memory_order_acquire);
}

} // namespace ef::core

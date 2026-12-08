/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file sample_collector.hpp
 * @brief Reads the sensor port, checks the sequence numbers and fills the ring
 * buffer.
 */

#ifndef CORE_SAMPLE_COLLECTOR_HPP
#define CORE_SAMPLE_COLLECTOR_HPP

#include <cstddef>
#include <cstdint>

#include "core/acquisition_types.hpp"
#include "core/module_log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

/// Producer side of the acquisition: the only one to push into the ring buffer.
class SampleCollector
{
  public:
    static constexpr std::size_t kReadBatch = 32;         ///< Samples asked per read.
    static constexpr std::size_t kMaxReadsPerCollect = 8; ///< Reads per collect() at most.

    SampleCollector(Sensor& sensor, SampleRing& ring, ModuleLog& log);
    SampleCollector(const SampleCollector&) = delete;
    SampleCollector& operator=(const SampleCollector&) = delete;

    Status start(SensorConfig config);
    Status stop();
    Status collect();
    [[nodiscard]] CollectorCounters counters() const;
    [[nodiscard]] SensorFault fault() const;

  private:
    Sensor& sensor_;
    SampleRing& ring_;
    ModuleLog& log_;
    bool running_{false};
    CollectorCounters counters_{};
    SensorFault fault_{SensorFault::None};
    uint32_t last_received_seq_num_{0};
    bool first_sample_arrived_{false};
    bool overflowing_{false};
};

} // namespace ef::core

#endif /* CORE_SAMPLE_COLLECTOR_HPP */

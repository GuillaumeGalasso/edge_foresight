/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file acquisition.hpp
 * @brief Facade of the acquisition: one start and one stop for the collector,
 * the ring buffer and the windower.
 */

#ifndef CORE_ACQUISITION_HPP
#define CORE_ACQUISITION_HPP

#include <cstddef>
#include <span>

#include "core/acquisition_types.hpp"
#include "core/module_log.hpp"
#include "core/sample_collector.hpp"
#include "core/windower.hpp"
#include "ports/clock.hpp"
#include "ports/log.hpp"
#include "ports/sensor.hpp"
#include "ports/status.hpp"

namespace ef::core
{

class Acquisition
{
  public:
    Acquisition(Sensor& sensor, const Clock& clock, Log& log);
    Acquisition(const Acquisition&) = delete;
    Acquisition& operator=(const Acquisition&) = delete;

    Status start(AcquisitionConfig config);
    Status stop();
    Status collect();
    Status next_window(std::span<Sample> window, WindowInfo& info, bool& ready);
    [[nodiscard]] bool running() const;
    [[nodiscard]] CollectorCounters counters() const;
    [[nodiscard]] SensorFault fault() const;
    [[nodiscard]] std::size_t high_watermark() const;

  private:
    // TODO: tes membres privés. Ils sont construits dans l'ordre de leur
    // déclaration : la mémoire circulaire doit être déclarée avant la collecte et
    // le fenêtrage.
};

} // namespace ef::core

#endif /* CORE_ACQUISITION_HPP */

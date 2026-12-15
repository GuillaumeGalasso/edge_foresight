/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file results.hpp
 * @brief Results: builds the detection record of each window and passes it to
 * the transport port.
 *
 * @relation(SW-RES-001, scope=file)
 * @relation(SW-RES-002, scope=file)
 */

#ifndef CORE_RESULTS_HPP
#define CORE_RESULTS_HPP

#include <atomic>
#include <cstdint>

#include "core/acquisition_types.hpp"
#include "core/detector.hpp"
#include "ports/transport.hpp"

namespace ef::core
{

/**
 * @brief Builds one detection record per window and publishes it.
 *
 * Passive; never blocks (the transport port never blocks). Not copyable; the
 * transport must outlive it.
 */
class Results
{
  public:
    /// @param transport Transport port the records are published to.
    explicit Results(Transport& transport);

    Results(const Results&) = delete;
    Results& operator=(const Results&) = delete;

    /**
     * @brief Builds the detection record of a window and publishes it.
     *
     * Record: end of the window (from @p info), decision and score (from
     * @p result), type and model version (from @p detector).
     *
     * @param info Information of the window, from the acquisition.
     * @param result Decision and score of the window.
     * @param detector Detector that produced @p result.
     */
    void publish(const WindowInfo& info, const DetectorResult& result, const Detector& detector);

    /// @return Records passed to the transport since construction; saturates at its maximum.
    /// May be called from another thread than publish().
    [[nodiscard]] std::uint32_t published_count() const;

    /// @return Records dropped by the transport since its start (from the transport port).
    [[nodiscard]] std::uint32_t dropped_count() const;

  private:
    Transport& transport_;                          ///< Not owned.
    std::atomic<std::uint32_t> published_count_{0}; ///< Records passed to the transport; saturates.
};

} // namespace ef::core

#endif /* CORE_RESULTS_HPP */

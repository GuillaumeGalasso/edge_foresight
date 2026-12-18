/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Transport port: publication of the records to the upper layer.
 *
 * Records are copied into a bounded queue owned by the adapter: no allocation.
 *
 * @relation(SW-PORT-002, scope=file)
 */

#ifndef PORTS_TRANSPORT_HPP
#define PORTS_TRANSPORT_HPP

#include <cstdint>

#include "detection.hpp"
#include "health.hpp"

namespace ef
{

/**
 * @brief Destination of the detection and health records.
 *
 * Safe to call from any thread: called by the processing thread, the health
 * thread and the communication thread.
 * Link errors are handled inside the adapter, which counts them and logs
 * the start of a saturation rather than every dropped record. Not copyable.
 */
class Transport
{
  public:
    Transport(const Transport&) = delete;
    Transport& operator=(const Transport&) = delete;

    /**
     * @brief Publish a health record.
     *
     * Never blocks. The record is copied into a bounded queue; when the queue
     * is full, the oldest record is dropped and counted (see dropped_count()).
     *
     * @param[in] system_health_status Record to publish; the caller keeps it.
     *
     * @relation(SW-TRN-001, scope=function)
     */
    virtual void publish(const Health& system_health_status) = 0;

    /**
     * @brief Publish a detection record.
     *
     * Never blocks. The record is copied into a bounded queue; when the queue
     * is full, the oldest record is dropped and counted (see dropped_count()).
     *
     * @param[in] detection_status Record to publish; the caller keeps it.
     *
     * @relation(SW-TRN-001, scope=function)
     */
    virtual void publish(const Detection& detection_status) = 0;

    /**
     * @brief Whether the upper application layer is reachable.
     *
     * Returns immediately. Records published while unreachable are queued,
     * then dropped as described in publish().
     *
     * @return true if the upper application layer is reachable.
     *
     * @relation(SW-TRN-002, scope=function)
     */
    [[nodiscard]] virtual bool connected() const = 0;

    /**
     * @brief Number of records dropped since start.
     *
     * Returns immediately. The count never decreases.
     *
     * @return Number of dropped records.
     *
     * @relation(SW-TRN-001, scope=function)
     */
    [[nodiscard]] virtual std::uint32_t dropped_count() const = 0;

  protected:
    Transport() = default;
    ~Transport() = default;
};

} // namespace ef

#endif /* PORTS_TRANSPORT_HPP */
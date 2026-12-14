/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ring_buffer.hpp
 * @brief Fixed-capacity single-producer single-consumer ring buffer, with no
 * lock.
 *
 * @relation(SW-ACQ-001, scope=file)
 * @relation(SW-ACQ-003, scope=file)
 */

#ifndef CORE_RING_BUFFER_HPP
#define CORE_RING_BUFFER_HPP

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace ef::core
{

/**
 * @brief Ring buffer of @p Capacity items of type @p T.
 *
 * Contract: one producer only calls push(); one consumer only calls size(),
 * peek(), discard() and discard_all(). Not copyable.
 *
 * The indices are free-running 32-bit counters: the number of items is
 * write - read, modulo 2^32, and an index is masked with Capacity - 1 only to
 * reach the storage. Ordering: each side publishes its own index with release
 * once the item is written (push) or no longer read (discard), and reads the
 * index of the other side with acquire, so that it sees the items, or the free
 * places, that index stands for. The high watermark is a statistic of the
 * producer and uses relaxed.
 *
 * @tparam T Item type, copied in and out.
 * @tparam Capacity Number of items, a power of two.
 */
template <typename T, std::size_t Capacity> class RingBuffer
{
    static_assert(Capacity >= 2, "a ring buffer holds at least two items");
    static_assert(std::has_single_bit(Capacity),
                  "the capacity must be a power of two: index by mask, and "
                  "indices that wrap at 2^32");
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free,
                  "the indices must be lock-free atomics: no lock on the data path");

  public:
    RingBuffer() = default;
    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    // ---- Producer side ----

    /// Adds @p item; false, and nothing changed, when the buffer is full.
    [[nodiscard]] bool push(const T& item)
    {
        bool res = false;

        if (size() < capacity())
        {
            const std::uint32_t write = write_idx_.load(std::memory_order_acquire) & (Capacity - 1);

            buffer_[write] = item;
            write_idx_.fetch_add(1, std::memory_order_release);

            if (size() > high_watermark_.load(std::memory_order_relaxed))
            {
                high_watermark_.fetch_add(1, std::memory_order_relaxed);
            }

            res = true;
        }
        return res;
    }

    // ---- Consumer side ----

    /// @return Number of items buffered.
    [[nodiscard]] std::size_t size() const
    {
        return (write_idx_.load(std::memory_order_acquire) -
                read_idx_.load(std::memory_order_acquire));
    }

    /// @return Item at @p offset from the oldest, without removing it.
    /// Precondition: offset < size().
    [[nodiscard]] T peek(std::size_t offset) const
    {
        const std::uint32_t read =
            (read_idx_.load(std::memory_order_acquire) + offset) & (Capacity - 1);
        return buffer_[read];
    }

    /// Removes the @p count oldest items, at most size().
    void discard(std::size_t count)
    {
        // Advance the free-running index; never store a masked value.
        read_idx_.fetch_add(static_cast<std::uint32_t>(std::min(count, size())),
                            std::memory_order_release);
    }

    /// Removes every item.
    void discard_all()
    {
        read_idx_.store(write_idx_.load(std::memory_order_acquire), std::memory_order_release);
    }

    // ---- Either side ----

    /// @return Number of items the buffer can hold.
    [[nodiscard]] static constexpr std::size_t capacity()
    {
        return Capacity;
    }

    /// @return Highest number of items buffered since construction.
    [[nodiscard]] std::size_t high_watermark() const
    {
        return high_watermark_.load(std::memory_order_relaxed);
    }

  private:
    std::atomic<std::uint32_t> write_idx_{0};      ///< Free-running; written by the producer only.
    std::atomic<std::uint32_t> read_idx_{0};       ///< Free-running; written by the consumer only.
    std::array<T, Capacity> buffer_{};             ///< Storage, indexed by index & (Capacity - 1).
    std::atomic<std::uint32_t> high_watermark_{0}; ///< Written by the producer only.
};

} // namespace ef::core

#endif /* CORE_RING_BUFFER_HPP */

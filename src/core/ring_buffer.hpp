/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ring_buffer.hpp
 * @brief Fixed-capacity single-producer single-consumer ring buffer, with no
 * lock.
 */

#ifndef CORE_RING_BUFFER_HPP
#define CORE_RING_BUFFER_HPP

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
 * peek(), discard() and discard_all().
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

        if (this->size() < this->capacity())
        {
            const std::uint32_t write = write_idx_ & (Capacity - 1);

            buffer_[write] = item;
            write_idx_++;

            if (this->size() > high_watermark_)
            {
                high_watermark_++;
            }

            res = true;
        }
        return res;
    }

    // ---- Consumer side ----

    /// @return Number of items buffered.
    [[nodiscard]] std::size_t size() const
    {
        return (write_idx_ - read_idx_);
    }

    /// @return Item at @p offset from the oldest, without removing it.
    /// Precondition: offset < size().
    [[nodiscard]] T peek(std::size_t offset) const
    {
        const std::uint32_t read = (read_idx_ + offset) & (Capacity - 1);
        return buffer_[read];
    }

    /// Removes the @p count oldest items, at most size().
    void discard(std::size_t count)
    {
        std::uint32_t read = read_idx_ & (Capacity - 1);
        std::uint32_t del_count = std::min(count, this->size());

        read_idx_.store(read + del_count, std::memory_order_release);
    }

    /// Removes every item.
    void discard_all()
    {
        std::uint32_t read = read_idx_ & (Capacity - 1);
        read_idx_.store(read + this->size(), std::memory_order_release);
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
        return high_watermark_;
    }

  private:
    // TODO: tes membres privés (stockage, index d'écriture, index de lecture, niveau maximum).
    std::atomic<std::uint32_t> write_idx_{0};
    std::atomic<std::uint32_t> read_idx_{0};
    std::array<T, Capacity> buffer_{};
    std::atomic<std::uint32_t> high_watermark_{0};
};

} // namespace ef::core

#endif /* CORE_RING_BUFFER_HPP */

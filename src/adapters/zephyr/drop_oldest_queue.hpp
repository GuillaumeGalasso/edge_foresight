/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drop_oldest_queue.hpp
 * @brief Fixed-capacity FIFO that drops its oldest item to make room for a new
 * one.
 *
 * @relation(SW-TRN-001, scope=file)
 */

#ifndef ADAPTERS_ZEPHYR_DROP_OLDEST_QUEUE_HPP
#define ADAPTERS_ZEPHYR_DROP_OLDEST_QUEUE_HPP

#include <array>
#include <cstddef>

namespace ef::adapter::zephyr
{

/**
 * @brief First in, first out; when full, a push drops the oldest item.
 *
 * Not thread-safe: the owner serialises every call (the console transport
 * holds a lock around them). Unlike the ring buffer of the acquisition, which
 * drops the new item and needs no lock, this queue keeps the most recent items.
 *
 * @tparam T Item type, copied in and out.
 * @tparam Capacity Number of items, at least 1.
 */
template <typename T, std::size_t Capacity> class DropOldestQueue
{
    static_assert(Capacity > 0, "a queue holds at least one item");

  public:
    DropOldestQueue() = default;

    /**
     * @brief Appends @p item; when full, drops the oldest item first.
     * @return True when an item was dropped to make room.
     */
    bool push(const T& item)
    {
        bool res = false;

        if (size() == Capacity)
        {
            // Reuses pop(): the oldest leaves, the push below is then the normal case.
            T dropped{};
            (void)pop(dropped);
            res = true;
        }

        const std::size_t idx = (older_idx_ + count_) % Capacity;
        queue_[idx] = item;
        count_++;

        return res;
    }

    /**
     * @brief Removes the oldest item.
     * @param item Oldest item; untouched when empty.
     * @return False when the queue is empty.
     */
    bool pop(T& item)
    {
        bool res = false;

        if (size() != 0)
        {
            item = queue_[older_idx_];
            older_idx_ = (older_idx_ + 1) % Capacity;
            count_--;
            res = true;
        }

        return res;
    }

    /// @return Number of items held.
    [[nodiscard]] std::size_t size() const
    {
        return count_;
    }

    /// @return Capacity.
    [[nodiscard]] static constexpr std::size_t capacity()
    {
        return Capacity;
    }

  private:
    std::size_t older_idx_{};         ///< Slot of the oldest item.
    std::size_t count_{};             ///< Items held, 0 to Capacity.
    std::array<T, Capacity> queue_{}; ///< Storage, used as a ring.
};

} // namespace ef::adapter::zephyr

#endif // ADAPTERS_ZEPHYR_DROP_OLDEST_QUEUE_HPP

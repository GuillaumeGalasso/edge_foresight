/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_log.cpp
 * @brief Fake of the log port: keeps what was logged, for the test to check.
 */

#include "fakes/fake_log.hpp"

#include <algorithm>
#include <numeric>

namespace ef::test
{

namespace
{

/// Copies @p text into @p storage, truncated to its size; returns the characters copied.
std::size_t copy_text(std::string_view text, std::array<char, FakeLog::kMaxText>& storage)
{
    const std::size_t size = std::min(text.size(), storage.size());
    std::copy_n(text.begin(), size, storage.begin());
    return size;
}

} // namespace

void FakeLog::log(Severity severity, std::string_view module, std::string_view message)
{
    ++counts_.at(static_cast<std::size_t>(severity));
    last_severity_ = severity;
    last_module_size_ = copy_text(module, last_module_);
    last_message_size_ = copy_text(message, last_message_);
}

std::size_t FakeLog::count(Severity severity) const
{
    return counts_.at(static_cast<std::size_t>(severity));
}

std::size_t FakeLog::total() const
{
    return std::accumulate(counts_.begin(), counts_.end(), std::size_t{0});
}

std::string_view FakeLog::last_module() const
{
    return {last_module_.data(), last_module_size_};
}

std::string_view FakeLog::last_message() const
{
    return {last_message_.data(), last_message_size_};
}

void FakeLog::clear()
{
    counts_ = {};
    last_module_size_ = 0;
    last_message_size_ = 0;
}

} // namespace ef::test

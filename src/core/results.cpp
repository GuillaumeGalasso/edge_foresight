/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file results.cpp
 * @brief Detection records and their publication.
 */

#include "core/results.hpp"

// TODO: ton code (ticket 10, step 2). These bodies only make the tests build.

namespace ef::core
{

Results::Results(Transport& transport)
{
}

void Results::publish(const WindowInfo& info, const DetectorResult& result,
                      const Detector& detector)
{
}

std::uint32_t Results::published_count() const
{
    return 0;
}

std::uint32_t Results::dropped_count() const
{
    return 0;
}

} // namespace ef::core

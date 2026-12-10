/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file fake_transport.cpp
 * @brief Fake of the transport port.
 */

#include "fakes/fake_transport.hpp"

namespace ef::test
{

void FakeTransport::publish(const Health& system_health_status)
{
    last_health_ = system_health_status;
    ++health_count_;
}

void FakeTransport::publish(const Detection& detection_status)
{
    last_detection_ = detection_status;
    ++detection_count_;
}

void FakeTransport::clear()
{
    detection_count_ = 0;
    health_count_ = 0;
    last_detection_ = Detection{};
    last_health_ = Health{};
}

} // namespace ef::test

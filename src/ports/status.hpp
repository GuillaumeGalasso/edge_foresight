/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Status returned by every port operation.
 *
 * @relation(SW-PORT-001, scope=file)
 */

#ifndef PORTS_STATUS_HPP
#define PORTS_STATUS_HPP

#include <cstdint>

namespace ef
{

/// Result of a port operation. Marked [[nodiscard]]: a status cannot be ignored.
enum class [[nodiscard]] Status : std::uint8_t
{
    Ok,               ///< The operation completed successfully.
    InvalidArgument,  ///< An argument or a configuration is out of range or not supported.
    Timeout,          ///< The operation did not complete within its time limit.
    IoError,          ///< The device or the link reported a failure, or is absent.
    NotSupported,     ///< The operation is not available on this implementation.
    IntegrityFailure, ///< Data failed an integrity or authenticity check (hash, signature).
};

} // namespace ef

#endif /* PORTS_STATUS_HPP */
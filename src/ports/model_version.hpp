/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Version of a model artifact, shared by detection and health records.
 *
 * @relation(SW-RES-001, scope=file)
 * @relation(SW-HLTH-003, scope=file)
 */

#ifndef PORTS_MODEL_VERSION_HPP
#define PORTS_MODEL_VERSION_HPP

#include <cstdint>

namespace ef
{

/// Semantic version of the model artifact (see the model lifecycle note).
struct ModelVersion
{
    std::uint16_t major; ///< Incompatible change of the model input or output.
    std::uint16_t minor; ///< Compatible change: new training, same interface.
    std::uint16_t patch; ///< Fix without behaviour change: metadata, packaging.
};

} // namespace ef

#endif /* PORTS_MODEL_VERSION_HPP */
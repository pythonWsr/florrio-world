#pragma once

#include "host/linear_memory.hpp"
#include "core/scalar_animation.hpp"

#include <cstdint>

namespace florr::client::host {

// Frozen-layout compatibility for the transform resolver. Animation behavior
// itself is owned by the typed core state.
double interpolate_scalar(core::LinearMemory memory, std::uint32_t scalar,
                          core::ScalarClock clock) noexcept;
double interpolate_scalar_at(core::LinearMemory memory, std::uint32_t address,
                             std::uint32_t offset,
                             core::ScalarClock clock) noexcept;
float interpolate_float_scalar(core::LinearMemory memory, std::uint32_t scalar,
                               core::ScalarClock clock) noexcept;
double interpolate_angle(core::LinearMemory memory, std::uint32_t scalar,
                         core::ScalarClock clock) noexcept;
core::TransformAnimation read_transform_animation(
    core::LinearMemory memory, std::uint32_t transform) noexcept;
void write_transform_animation(
    core::LinearMemory memory, std::uint32_t transform,
    const core::TransformAnimation& animation) noexcept;
void snap_pending_transform(core::LinearMemory memory, std::uint32_t transform,
                            core::ScalarClock clock) noexcept;

}  // namespace florr::client::host

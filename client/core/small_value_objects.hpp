#pragma once

#include "core/linear_memory.hpp"
#include "core/runtime_helpers.hpp"

#include <cstdint>

namespace florr::client::core {

// These constructors preserve the compact tagged layouts emitted by the
// client.  The first two bytes are an unaligned u16 discriminator; byte +2 is
// copied into the object's tag byte at +6.
std::uint32_t construct_24_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;  // f710
std::uint32_t construct_8_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;  // f857
std::uint32_t construct_32_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;  // f1094

}  // namespace florr::client::core

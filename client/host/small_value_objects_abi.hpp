#pragma once

#include "host/linear_memory.hpp"
#include "core/small_value_objects.hpp"
#include "host/runtime_helpers_abi.hpp"

#include <cstdint>

namespace florr::client::host {

core::SmallValueDescriptor read_small_value_descriptor(
    core::LinearMemory memory, std::uint32_t source) noexcept;
void write_small_value_object(
    core::LinearMemory memory, std::uint32_t destination,
    const core::SmallValueObject& value) noexcept;
std::uint32_t construct_small_value_object(
    core::LinearMemory memory, std::uint32_t source, core::SmallValueKind kind,
    const core::AllocationImport& allocation) noexcept;

}  // namespace florr::client::host

namespace florr::client::core {

std::uint32_t construct_24_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;
std::uint32_t construct_8_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;
std::uint32_t construct_32_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept;

}  // namespace florr::client::core

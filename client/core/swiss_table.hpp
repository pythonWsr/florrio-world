#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// f623: scan a Swiss-table control-byte region for the first available slot.
// result +0 receives the slot index; result +4 receives the probe distance
// in control-byte groups (eight bytes per step).
void find_first_available_slot(LinearMemory memory, std::uint32_t result,
                               std::uint32_t controls, std::uint32_t mask,
                               std::uint32_t hash) noexcept;

}  // namespace florr::client::core

#pragma once

#include "host/linear_memory.hpp"
#include "core/swiss_table.hpp"

#include <cstdint>

namespace florr::client::core {

// f623 compatibility result layout: slot at +0 and displacement at +4.
// Invalid ranges and exhausted tables trap at this candidate ABI boundary.
void find_first_available_slot(LinearMemory memory, std::uint32_t result,
                               std::uint32_t controls, std::uint32_t mask,
                               std::uint32_t hash) noexcept;

}  // namespace florr::client::core

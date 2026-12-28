#pragma once

#include "host/linear_memory.hpp"
#include "core/state_helpers.hpp"

#include <cstdint>

namespace florr::client::host {

// f713 host boundary. The Wasm global and caller slot remain explicit here;
// core/state_helpers only handles typed values.
std::uint32_t exchange_sentinel_state(
    core::LinearMemory memory, std::uint32_t caller_slot,
    std::uint32_t requested, std::uint32_t global_address,
    std::uint32_t sentinel) noexcept;

// f714 host boundary for the cursor object layout.
void update_cursor_state(core::LinearMemory memory, std::uint32_t object,
                         std::int64_t delta) noexcept;

}  // namespace florr::client::host

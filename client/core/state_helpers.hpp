#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// f713 exchanges a caller-owned slot with the process state at global_address.
// A requested value of zero leaves the global untouched; -1 selects the
// sentinel value 6579704 for the global and maps an existing sentinel back to
// -1 in the caller's slot.
std::uint32_t exchange_sentinel_state(
    LinearMemory memory, std::uint32_t caller_slot, std::uint32_t requested,
    std::uint32_t global_address = 6568924u,
    std::uint32_t sentinel = 6579704u) noexcept;

// f714 writes the supplied timestamp at +112, records the signed distance
// between +44 and +4 at +120, and advances +104 only when the requested delta
// exceeds the current distance.
void update_cursor_state(LinearMemory memory, std::uint32_t object,
                         std::int64_t delta) noexcept;

}  // namespace florr::client::core

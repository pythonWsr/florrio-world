#pragma once

#include <bit>
#include <cstdint>

namespace florr::client::core {

struct SentinelState {
  std::uint32_t global{};
  std::uint32_t caller{};
};

// f713 exchanges a caller value with the process sentinel state. A requested
// zero leaves the global value unchanged; UINT32_MAX selects the supplied
// sentinel. The previous global value is always returned in caller, mapping
// the sentinel back to UINT32_MAX.
[[nodiscard]] SentinelState exchange_sentinel(
    SentinelState state, std::uint32_t requested,
    std::uint32_t sentinel) noexcept;

struct CursorState {
  // current/base/cursor are the values read from the client object. The
  // remaining fields are outputs written by the ABI adapter.
  std::int32_t current{};
  std::int32_t base{};
  std::int32_t cursor{};
  std::int64_t delta{};
  std::int64_t distance{};
};

// f714 updates the timestamp and wrapped signed distance, then advances the
// cursor only when the requested delta exceeds its current signed distance.
// Arithmetic explicitly follows Wasm i32.wrap_i64/i32.sub semantics.
[[nodiscard]] CursorState update_cursor(CursorState state,
                                         std::int64_t delta) noexcept;

}  // namespace florr::client::core

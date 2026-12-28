#include "core/state_helpers.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using florr::client::core::CursorState;
using florr::client::core::SentinelState;
using florr::client::core::exchange_sentinel;
using florr::client::core::update_cursor;

namespace {

void sentinel_exchange_is_value_oriented() {
  constexpr auto sentinel = 6579704u;
  auto state = exchange_sentinel({.global = sentinel}, 0, sentinel);
  assert(state.global == sentinel && state.caller == 0xffffffffu);

  state = exchange_sentinel({.global = 17}, 0xffffffffu, sentinel);
  assert(state.global == sentinel && state.caller == 17);

  state = exchange_sentinel({.global = 23}, 41, sentinel);
  assert(state.global == 41 && state.caller == 23);
}

void cursor_update_matches_wasm_wrap_semantics() {
  auto state = update_cursor(
      {.current = 130, .base = 100, .cursor = 120}, 40);
  assert(state.delta == 40 && state.distance == 30 && state.cursor == 120);

  state = update_cursor(
      {.current = 130, .base = 100, .cursor = 120}, 0);
  assert(state.delta == 0 && state.distance == 30 && state.cursor == 120);

  state = update_cursor(
      {.current = std::numeric_limits<std::int32_t>::min(),
       .base = std::numeric_limits<std::int32_t>::max(),
       .cursor = std::numeric_limits<std::int32_t>::max()},
      2);
  assert(state.distance == 1 &&
         state.cursor == std::numeric_limits<std::int32_t>::max());

  state = update_cursor(
      {.current = 0, .base = std::numeric_limits<std::int32_t>::max(),
       .cursor = 0},
      1);
  assert(state.distance == -2147483647 && state.cursor == 0);
}

}  // namespace

int main() {
  sentinel_exchange_is_value_oriented();
  cursor_update_matches_wasm_wrap_semantics();
}

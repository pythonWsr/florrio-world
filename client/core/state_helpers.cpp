#include "core/state_helpers.hpp"

namespace florr::client::core {

SentinelState exchange_sentinel(SentinelState state,
                                std::uint32_t requested,
                                std::uint32_t sentinel) noexcept {
  const auto previous = state.global;
  if (requested != 0) {
    state.global = requested == 0xffffffffu ? sentinel : requested;
  }
  state.caller = previous == sentinel ? 0xffffffffu : previous;
  return state;
}

CursorState update_cursor(CursorState state, std::int64_t delta) noexcept {
  const auto wrap_i32 = [](std::uint32_t value) noexcept {
    return std::bit_cast<std::int32_t>(value);
  };
  const auto wrapped_difference = [&](std::int32_t left,
                                      std::int32_t right) noexcept {
    return wrap_i32(static_cast<std::uint32_t>(left) -
                    static_cast<std::uint32_t>(right));
  };

  state.delta = delta;
  state.distance = wrapped_difference(state.current, state.base);
  auto cursor = state.cursor;
  if (delta != 0 &&
      static_cast<std::int64_t>(wrapped_difference(cursor, state.base)) >
          delta) {
    cursor = wrap_i32(static_cast<std::uint32_t>(state.base) +
                      static_cast<std::uint32_t>(delta));
  }
  state.cursor = cursor;
  return state;
}

}  // namespace florr::client::core

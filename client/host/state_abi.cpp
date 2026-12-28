#include "host/state_abi.hpp"

namespace florr::client::host {
namespace {

struct CursorMemoryLayout {
  static constexpr std::uint32_t base = 4;
  static constexpr std::uint32_t cursor = 8;
  static constexpr std::uint32_t current = 44;
  static constexpr std::uint32_t delta = 112;
  static constexpr std::uint32_t distance = 120;
  static constexpr std::uint32_t updated_cursor = 104;
};

}  // namespace

std::uint32_t exchange_sentinel_state(
    core::LinearMemory memory, std::uint32_t caller_slot,
    std::uint32_t requested, std::uint32_t global_address,
    std::uint32_t sentinel) noexcept {
  auto state = core::SentinelState{
      .global = memory.load<std::uint32_t>(global_address), .caller = 0};
  state = core::exchange_sentinel(state, requested, sentinel);
  if (requested != 0) memory.store<std::uint32_t>(global_address, 0, state.global);
  memory.store<std::uint32_t>(caller_slot, 0, state.caller);
  return caller_slot;
}

void update_cursor_state(core::LinearMemory memory, std::uint32_t object,
                         std::int64_t delta) noexcept {
  auto state = core::CursorState{
      .current = memory.load<std::int32_t>(object, CursorMemoryLayout::current),
      .base = memory.load<std::int32_t>(object, CursorMemoryLayout::base),
      .cursor = memory.load<std::int32_t>(object, CursorMemoryLayout::cursor)};
  state = core::update_cursor(state, delta);
  memory.store<std::int64_t>(object, CursorMemoryLayout::delta, state.delta);
  memory.store<std::int64_t>(object, CursorMemoryLayout::distance, state.distance);
  memory.store<std::int32_t>(object, CursorMemoryLayout::updated_cursor,
                             state.cursor);
}

}  // namespace florr::client::host

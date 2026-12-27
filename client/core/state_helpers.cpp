#include "core/state_helpers.hpp"

namespace florr::client::core {

std::uint32_t exchange_sentinel_state(
    LinearMemory memory, std::uint32_t caller_slot, std::uint32_t requested,
    std::uint32_t global_address, std::uint32_t sentinel) noexcept {
  const auto previous = memory.load<std::uint32_t>(global_address);
  if (requested != 0) {
    memory.store<std::uint32_t>(
        global_address, 0, requested == 0xffffffffu ? sentinel : requested);
  }
  memory.store<std::uint32_t>(
      caller_slot, 0, previous == sentinel ? 0xffffffffu : previous);
  return caller_slot;
}

void update_cursor_state(LinearMemory memory, std::uint32_t object,
                         std::int64_t delta) noexcept {
  memory.store<std::int64_t>(object, 112, delta);

  const auto current = memory.load<std::int32_t>(object, 44);
  const auto base = memory.load<std::int32_t>(object, 4);
  const auto distance = static_cast<std::int64_t>(current - base);
  memory.store<std::int64_t>(object, 120, distance);

  auto cursor = memory.load<std::int32_t>(object, 8);
  if (delta != 0 &&
      static_cast<std::int64_t>(cursor - base) > delta) {
    cursor = static_cast<std::uint32_t>(
        static_cast<std::int32_t>(base) + static_cast<std::int32_t>(delta));
  }
  memory.store<std::int32_t>(object, 104, static_cast<std::int32_t>(cursor));
}

}  // namespace florr::client::core

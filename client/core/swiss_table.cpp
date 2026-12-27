#include "core/swiss_table.hpp"

#include <bit>

namespace florr::client::core {

void find_first_available_slot(LinearMemory memory, std::uint32_t result,
                               std::uint32_t controls, std::uint32_t mask,
                               std::uint32_t hash) noexcept {
  // f623 initializes the probe group from the high hash bits and starts at
  // displacement zero. All i32 arithmetic below intentionally wraps.
  std::uint32_t displacement = 0;
  std::uint32_t group =
      (hash >> 7) & mask;
  auto available = [&]() noexcept {
    const auto control = memory.load<std::uint64_t>(controls + group);
    return control & ((~control) << 7) & 0x8080808080808080ull;
  };

  auto candidates = available();
  while (candidates == 0) {
    displacement += 8;
    group = (group + displacement) & mask;
    candidates = available();
  }

  memory.store<std::uint32_t>(result, 4, displacement);
  const auto byte = static_cast<std::uint32_t>(std::countr_zero(candidates)) >> 3;
  const auto slot = (group + byte) & mask;
  memory.store<std::uint32_t>(result, 0, slot);
}

}  // namespace florr::client::core

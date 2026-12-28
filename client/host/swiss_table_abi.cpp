#include "host/swiss_table_abi.hpp"

namespace florr::client::core {

void find_first_available_slot(LinearMemory memory, std::uint32_t result,
                               std::uint32_t controls, std::uint32_t mask,
                               std::uint32_t hash) noexcept {
  if (!ProbeSequence::valid_mask(mask)) __builtin_trap();
  const auto count = static_cast<std::uint64_t>(mask) + probe_group_width;
  const auto bytes = memory.region(controls, count);
  const auto probe = find_first_available_slot(
      std::span<const std::uint8_t>(
          reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()),
      mask, hash);
  if (!probe) __builtin_trap();
  memory.store<std::uint32_t>(result, 4, probe.displacement);
  memory.store<std::uint32_t>(result, 0, probe.slot);
}

}  // namespace florr::client::core

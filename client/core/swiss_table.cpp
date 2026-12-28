#include "core/swiss_table.hpp"

#include <algorithm>
#include <bit>

namespace florr::client::core {

ProbeSequence::ProbeSequence(std::uint32_t mask, std::uint32_t hash) noexcept
    : mask_(mask), group_((hash >> 7) & mask) {}

bool ProbeSequence::valid_mask(std::uint32_t mask) noexcept {
  return std::has_single_bit(static_cast<std::uint64_t>(mask) + 1);
}

void ProbeSequence::advance() noexcept {
  displacement_ += static_cast<std::uint32_t>(probe_group_width);
  group_ = (group_ + displacement_) & mask_;
}

ProbeResult find_first_available_slot(
    std::span<const std::uint8_t> controls, std::uint32_t mask,
    std::uint32_t hash) noexcept {
  const auto capacity = static_cast<std::uint64_t>(mask) + 1;
  if (!ProbeSequence::valid_mask(mask) ||
      controls.size() < capacity + probe_group_width - 1) {
    return {};
  }
  ProbeSequence sequence(mask, hash);
  const auto groups = std::max<std::uint64_t>(1, capacity / probe_group_width);
  for (std::uint64_t probe = 0; probe < groups; ++probe) {
    const auto group = controls.subspan(sequence.group(), probe_group_width);
    const auto available = std::find_if(
        group.begin(), group.end(),
        [](std::uint8_t control) { return (control & 0x81u) == 0x80u; });
    if (available != group.end()) {
      const auto byte = static_cast<std::uint32_t>(available - group.begin());
      return {ProbeStatus::found, (sequence.group() + byte) & mask,
              sequence.displacement()};
    }
    if (probe + 1 != groups) sequence.advance();
  }
  return {ProbeStatus::full, 0, sequence.displacement()};
}

}  // namespace florr::client::core

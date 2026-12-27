#include "core/descriptor_helpers.hpp"

namespace florr::client::core {
namespace {

constexpr std::uint32_t kDescriptorTableA = 4422848;
constexpr std::uint32_t kDescriptorTableB = 4422928;

std::uint32_t descriptor_table_base(LinearMemory memory,
                                    std::uint32_t descriptor) noexcept {
  // WAT pushes table A, table B, then the byte flag for select. WebAssembly
  // select returns its first value when the flag is nonzero.
  return memory.load<std::uint8_t>(descriptor, 28) != 0 ? kDescriptorTableA
                                                        : kDescriptorTableB;
}

float descriptor_table_scale(LinearMemory memory, std::uint32_t descriptor,
                             double multiplier) noexcept {
  const auto index = memory.load<std::uint8_t>(descriptor, 5);
  const auto base = descriptor_table_base(memory, descriptor);
  return static_cast<float>(
      memory.load<double>(base + static_cast<std::uint32_t>(index) * 8) *
      multiplier);
}

}  // namespace

std::uint32_t descriptor_kind_is_below_seven(LinearMemory memory,
                                             std::uint32_t descriptor,
                                             std::uint32_t) noexcept {
  return memory.load<std::uint8_t>(descriptor, 5) < 7;
}

std::uint32_t descriptor_parent_flag_clear(LinearMemory memory, std::uint32_t,
                                           std::uint32_t record) noexcept {
  const auto parent = memory.load<std::uint32_t>(record, 64);
  return memory.load<std::uint8_t>(parent, 12) == 0;
}

void initialize_descriptor_marker(LinearMemory memory, std::uint32_t destination,
                                  std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(destination, 4, 1);
  memory.store<std::uint32_t>(destination, 0, 1091043328u);
}

void initialize_marker_10(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(destination, 4, 1);
  memory.store<std::uint32_t>(destination, 0, 1092616192u);
}

void initialize_marker_14(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(destination, 4, 1);
  memory.store<std::uint32_t>(destination, 0, 1096810496u);
}

void initialize_marker_50(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(destination, 4, 1);
  memory.store<std::uint32_t>(destination, 0, 1112014848u);
}

void initialize_marker_10_if_present(LinearMemory memory,
                                    std::uint32_t destination, std::uint32_t,
                                    std::uint32_t source) noexcept {
  if (memory.load<std::uint8_t>(source) == 0) {
    memory.store<std::uint8_t>(destination, 0, 0);
    memory.store<std::uint8_t>(destination, 4, 0);
    return;
  }
  memory.store<std::uint32_t>(destination, 0, 1092616192u);
  memory.store<std::uint8_t>(destination, 4, 1);
}

float descriptor_scale_12(LinearMemory memory, std::uint32_t descriptor) noexcept {
  return descriptor_table_scale(memory, descriptor, 1.2);
}

float descriptor_scale_10(LinearMemory memory, std::uint32_t descriptor) noexcept {
  return descriptor_table_scale(memory, descriptor, 10.0);
}

float descriptor_scale_54(LinearMemory memory, std::uint32_t descriptor) noexcept {
  return descriptor_table_scale(memory, descriptor, 5.4);
}

std::uint32_t descriptor_state(LinearMemory memory,
                               std::uint32_t descriptor) noexcept {
  const auto value = memory.load<std::uint8_t>(descriptor, 5);
  if (value == 0) return 1;
  const auto middle = value < 5 ? 3u : 5u;
  return value >= 3 ? middle : 2u;
}

std::uint32_t descriptor_rarity_bucket(LinearMemory memory,
                                       std::uint32_t descriptor) noexcept {
  const auto raw = memory.load<std::uint16_t>(descriptor, 4);
  const auto high = raw >> 8;
  const auto selected = high < 3 ? 3u : raw;
  return raw < 256 ? 1u : selected;
}

std::uint32_t descriptor_category(LinearMemory memory,
                                  std::uint32_t descriptor) noexcept {
  const auto value = memory.load<std::uint8_t>(descriptor, 5);
  const auto selected = value == 5 ? 3u : 2u;
  return value > 5 ? selected : value;
}

float descriptor_color_scale(LinearMemory memory,
                             std::uint32_t descriptor) noexcept {
  const auto value = static_cast<std::uint8_t>(
      memory.load<std::uint8_t>(descriptor, 4) - 19u);
  return value < 2 ? 85.0f : 60.0f;
}

}  // namespace florr::client::core

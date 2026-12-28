#include "core/descriptor_helpers.hpp"

namespace florr::client::core {

double DescriptorScaleTables::value(DescriptorFields fields) const noexcept {
  // Valid descriptors use the ten catalogue kinds represented by these
  // tables. Keep malformed ABI input deterministic instead of indexing into
  // an unrelated object when a caller supplies an out-of-range kind.
  if (fields.kind >= primary.size()) return 0.0;
  return (fields.alternate_scale ? alternate : primary)[fields.kind];
}

double descriptor_scale_value(DescriptorFields fields) noexcept {
  return kDescriptorScaleTables.value(fields);
}

float descriptor_scale_value(DescriptorFields fields,
                             double multiplier) noexcept {
  return static_cast<float>(descriptor_scale_value(fields) * multiplier);
}

bool descriptor_kind_is_below_seven(DescriptorFields fields) noexcept {
  return fields.kind < 7;
}

std::uint32_t descriptor_state(DescriptorFields fields) noexcept {
  const auto value = fields.kind;
  if (value == 0) return 1;
  const auto middle = value < 5 ? 3u : 5u;
  return value >= 3 ? middle : 2u;
}

std::uint32_t descriptor_rarity_bucket(DescriptorHeader header) noexcept {
  const auto raw = header.packed;
  const auto high = raw >> 8;
  const auto selected = high < 3 ? 3u : raw;
  return raw < 256 ? 1u : selected;
}

std::uint32_t descriptor_category(DescriptorFields fields) noexcept {
  const auto value = fields.kind;
  const auto selected = value == 5 ? 3u : 2u;
  return value > 5 ? selected : value;
}

float descriptor_color_scale(DescriptorHeader header) noexcept {
  const auto value =
      static_cast<std::uint8_t>(static_cast<std::uint8_t>(header.packed) - 19u);
  return value < 2 ? 85.0f : 60.0f;
}

FloatMarker descriptor_marker() noexcept {
  return marker_8_5();
}

FloatMarker marker_10() noexcept {
  return {10.0f, true};
}

FloatMarker marker_14() noexcept {
  return {14.0f, true};
}

FloatMarker marker_50() noexcept {
  return {50.0f, true};
}

FloatMarker marker_10_if_present(bool present) noexcept {
  return present ? marker_10() : FloatMarker{};
}

}  // namespace florr::client::core

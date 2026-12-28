#pragma once

#include <array>
#include <cstdint>

namespace florr::client::core {

// Descriptor helpers exchange this small value object at the semantic
// boundary. Wasm byte layout decoding is kept in the host adapter.
struct DescriptorFields {
  std::uint8_t kind{};
  bool alternate_scale{};
};

// The low-level descriptor header is a value, not a pointer. The high byte is
// used by rarity selection while the low byte is used by color selection.
struct DescriptorHeader {
  std::uint16_t packed{};
};

struct FloatMarker {
  float value{};
  bool present{};
};

struct DescriptorScaleTables {
  // The two ten-entry tables are the descriptor scale data embedded by the
  // original client. Keeping them typed avoids treating their Wasm addresses
  // as application state.
  std::array<double, 10> primary{
      1.0, 2.0, 4.0, 8.0, 16.0,
      32.0, 64.0, 128.0, 256.0, 256.0};
  std::array<double, 10> alternate{
      1.0, 1.3, 1.8, 2.3, 2.9,
      3.6, 4.4, 5.4, 6.4, 6.4};

  [[nodiscard]] double value(DescriptorFields fields) const noexcept;
};

inline constexpr DescriptorScaleTables kDescriptorScaleTables{};

[[nodiscard]] double descriptor_scale_value(
    DescriptorFields fields) noexcept;
[[nodiscard]] float descriptor_scale_value(
    DescriptorFields fields, double multiplier) noexcept;

[[nodiscard]] bool descriptor_kind_is_below_seven(
    DescriptorFields fields) noexcept;  // f2610
[[nodiscard]] std::uint32_t descriptor_state(DescriptorFields fields) noexcept;  // f7186
[[nodiscard]] std::uint32_t descriptor_rarity_bucket(
    DescriptorHeader header) noexcept;  // f7205
[[nodiscard]] std::uint32_t descriptor_category(
    DescriptorFields fields) noexcept;  // f7208
[[nodiscard]] float descriptor_color_scale(
    DescriptorHeader header) noexcept;  // f7386

[[nodiscard]] FloatMarker descriptor_marker() noexcept;  // f2614
[[nodiscard]] FloatMarker marker_10() noexcept;          // f2503
[[nodiscard]] FloatMarker marker_14() noexcept;          // f2653
[[nodiscard]] FloatMarker marker_50() noexcept;          // f7323
[[nodiscard]] FloatMarker marker_10_if_present(bool present) noexcept;  // f2776

[[nodiscard]] inline FloatMarker marker_8_5() noexcept {
  return {8.5f, true};
}

}  // namespace florr::client::core

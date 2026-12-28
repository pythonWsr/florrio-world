#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::core {

struct RecordReadiness {
  std::uint8_t primary_flag{};
  std::uint8_t secondary_flags{};
};

struct RecordWordSelection {
  std::uint32_t word{};
  bool indirect{};
};

struct RecordPayloadState {
  bool descriptor_present{};
  std::uint32_t payload{};
};

struct RecordFloatPosition {
  float x{};
  float y{};
};

struct RecordPosition {
  double x{};
  double y{};
};

struct RecordBytePair {
  std::uint8_t first{};
  std::uint8_t second{};
};

struct RecordPairMatch {
  RecordBytePair key{};
  bool blocked{};
};

struct RecordFieldKey {
  std::uint16_t prefix{};
  std::uint32_t first{};
  std::uint32_t second{};

  bool operator==(const RecordFieldKey&) const = default;
};

[[nodiscard]] bool record_ready_or_flag(RecordReadiness state) noexcept;  // f2734

// Sequence callers provide disjoint source and destination ranges. The host
// adapter retains the original sequential behavior for overlapping Wasm ranges.
[[nodiscard]] bool copy_byte_range(std::span<const std::byte> source,
                                   std::span<std::byte> destination) noexcept;  // f2827
[[nodiscard]] bool widen_signed_byte_range(
    std::span<const std::int8_t> source,
    std::span<std::int32_t> destination) noexcept;  // f2836

// An absent scalar selects the record itself at the ABI boundary.
[[nodiscard]] std::optional<std::uint8_t> select_byte_or_record(
    std::uint32_t value) noexcept;  // f2988
[[nodiscard]] std::optional<std::uint32_t> select_word_or_pointer(
    RecordWordSelection value) noexcept;  // f2990
[[nodiscard]] bool nested_record_has_payload(
    RecordPayloadState state) noexcept;  // f3167

// The legacy "less" names compare right < left; "greater" compares left < right.
[[nodiscard]] bool less_x(RecordFloatPosition left,
                           RecordFloatPosition right) noexcept;  // f3305
[[nodiscard]] bool greater_x(RecordFloatPosition left,
                              RecordFloatPosition right) noexcept;  // f3306
[[nodiscard]] bool less_y(RecordFloatPosition left,
                           RecordFloatPosition right) noexcept;  // f3307
[[nodiscard]] bool greater_y(RecordFloatPosition left,
                              RecordFloatPosition right) noexcept;  // f3308
[[nodiscard]] double subtract_position_component(double begin,
                                                  double end) noexcept;
[[nodiscard]] RecordPosition subtract_position(
    RecordPosition begin, RecordPosition end) noexcept;  // f3361
[[nodiscard]] bool record_matches_pair(RecordPairMatch record,
                                       RecordBytePair other) noexcept;  // f5237
[[nodiscard]] bool record_fields_differ(
    const RecordFieldKey& left, const RecordFieldKey& right) noexcept;  // f5410
[[nodiscard]] bool record_fields_equal(
    const RecordFieldKey& left, const RecordFieldKey& right) noexcept;  // f5411
[[nodiscard]] bool animation_bucket(std::uint8_t value) noexcept;  // f7806
[[nodiscard]] float animation_time_scale(std::uint8_t index) noexcept;  // f7865
[[nodiscard]] float rarity_time_scale(std::uint8_t rarity) noexcept;  // f7914

}  // namespace florr::client::core

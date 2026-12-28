#pragma once

#include "core/numeric_format.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::core {

// These records describe the values exchanged by the recovered helper family.
// Wasm addresses and field offsets are decoded by the host ABI adapter.
struct BytePair {
  std::uint8_t first{};
  std::uint8_t second{};
};

struct EdgeBytes {
  std::uint8_t first{};
  std::uint8_t last{};
};

struct IndexedValueRecord {
  WordPair metadata{};
  WordPair value{};
};

struct StoredWord {
  std::uint32_t value{};
  std::uint32_t status{3};
};

struct TaggedFloat {
  float value{};
  bool present{};
};

struct PairKey {
  std::uint8_t first{};
  std::uint8_t second{};
};

struct PairMatchRecord {
  PairKey key{};
  std::uint32_t selected{};
};

struct OptionalFloat {
  float value{};
  bool present{};
};

struct ConditionalWordPair {
  bool alternate{};
  WordPair primary{};
  WordPair secondary{};
};

struct OwnerWordPairSelection {
  bool record_selected{};
  WordPair record_pair{};
  WordPair owner_pair{};
};

struct TaggedWordPair {
  std::uint32_t tag{};
  WordPair words{};
};

[[nodiscard]] std::uint16_t read_u16_le(
    std::span<const std::byte> bytes) noexcept;
[[nodiscard]] std::uint32_t read_u24_le(
    std::span<const std::byte> bytes) noexcept;
[[nodiscard]] std::uint32_t read_u32_le(
    std::span<const std::byte> bytes) noexcept;

[[nodiscard]] std::uint16_t read_u16_le(
    std::span<const std::uint8_t> bytes) noexcept;
[[nodiscard]] std::uint32_t read_u24_le(
    std::span<const std::uint8_t> bytes) noexcept;
[[nodiscard]] std::uint32_t read_u32_le(
    std::span<const std::uint8_t> bytes) noexcept;

[[nodiscard]] const WordPair& indexed_record_value(
    std::span<const IndexedValueRecord> records, std::size_t index) noexcept;

[[nodiscard]] constexpr WordPair copy_word_pair(WordPair value) noexcept {
  return value;
}

[[nodiscard]] constexpr StoredWord store_argument(
    std::uint32_t value) noexcept {
  return {value, 3};
}

[[nodiscard]] constexpr TaggedFloat tagged_eleven() noexcept {
  return {11.0f, true};
}

[[nodiscard]] constexpr TaggedWordPair tagged_six(WordPair words) noexcept {
  return {6, words};
}

[[nodiscard]] constexpr bool equal_word(std::uint32_t left,
                                        std::uint32_t right) noexcept {
  return left == right;
}

[[nodiscard]] constexpr bool unequal_word(std::uint32_t left,
                                          std::uint32_t right) noexcept {
  return left != right;
}

[[nodiscard]] bool greater_than_point_9999(float value) noexcept;

[[nodiscard]] constexpr bool equal_bytes(BytePair left,
                                         BytePair right) noexcept {
  return left.first == right.first && left.second == right.second;
}

[[nodiscard]] constexpr EdgeBytes clear_edges(EdgeBytes value) noexcept {
  value.first = 0;
  value.last = 0;
  return value;
}

[[nodiscard]] constexpr std::uint16_t copy_u16(
    std::uint16_t value) noexcept {
  return value;
}

[[nodiscard]] constexpr std::uint32_t copy_u32(
    std::uint32_t value) noexcept {
  return value;
}

[[nodiscard]] constexpr std::uint32_t select_record_or_zero(
    PairMatchRecord record, PairKey other) noexcept {
  return record.key.first == other.first && record.key.second == other.second
             ? record.selected
             : 0;
}

[[nodiscard]] constexpr float select_float(OptionalFloat value) noexcept {
  return value.present ? value.value : 90.0f;
}

[[nodiscard]] constexpr WordPair select_conditional_pair(
    ConditionalWordPair value) noexcept {
  return value.alternate ? value.secondary : value.primary;
}

[[nodiscard]] constexpr WordPair select_owner_pair(
    OwnerWordPairSelection value) noexcept {
  return value.record_selected ? value.record_pair : value.owner_pair;
}

[[nodiscard]] constexpr float read_f32_or_90(OptionalFloat value) noexcept {
  return select_float(value);
}

[[nodiscard]] constexpr WordPair copy_record_word_pair(
    ConditionalWordPair value) noexcept {
  return select_conditional_pair(value);
}

[[nodiscard]] constexpr WordPair copy_selected_word_pair_plus_4(
    OwnerWordPairSelection value) noexcept {
  return select_owner_pair(value);
}

[[nodiscard]] constexpr WordPair copy_selected_word_pair(
    OwnerWordPairSelection value) noexcept {
  return select_owner_pair(value);
}

[[nodiscard]] constexpr std::int32_t constant_minus_two() noexcept {
  return -2;
}

[[nodiscard]] constexpr bool equal_first_bytes(std::uint8_t left,
                                               std::uint8_t right) noexcept {
  return left == right;
}

}  // namespace florr::client::core

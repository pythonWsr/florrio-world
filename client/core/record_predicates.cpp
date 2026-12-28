#include "core/record_predicates.hpp"

#include "core/animation_tables.hpp"

#include <algorithm>

namespace florr::client::core {

bool record_ready_or_flag(RecordReadiness state) noexcept {
  return state.primary_flag == 0 || (state.secondary_flags & 16u) == 0;
}

bool copy_byte_range(std::span<const std::byte> source,
                     std::span<std::byte> destination) noexcept {
  if (destination.size() < source.size()) return false;
  std::copy(source.begin(), source.end(), destination.begin());
  return true;
}

bool widen_signed_byte_range(
    std::span<const std::int8_t> source,
    std::span<std::int32_t> destination) noexcept {
  if (destination.size() < source.size()) return false;
  std::transform(source.begin(), source.end(), destination.begin(),
                 [](std::int8_t value) {
                   return static_cast<std::int32_t>(value);
                 });
  return true;
}

std::optional<std::uint8_t> select_byte_or_record(
    std::uint32_t value) noexcept {
  if ((value & 0x80u) != 0) return std::nullopt;
  return static_cast<std::uint8_t>(value);
}

std::optional<std::uint32_t> select_word_or_pointer(
    RecordWordSelection value) noexcept {
  if (!value.indirect) return std::nullopt;
  return value.word;
}

bool nested_record_has_payload(RecordPayloadState state) noexcept {
  return state.descriptor_present && state.payload != 0;
}

bool less_x(RecordFloatPosition left, RecordFloatPosition right) noexcept {
  return right.x < left.x;
}

bool greater_x(RecordFloatPosition left, RecordFloatPosition right) noexcept {
  return left.x < right.x;
}

bool less_y(RecordFloatPosition left, RecordFloatPosition right) noexcept {
  return right.y < left.y;
}

bool greater_y(RecordFloatPosition left, RecordFloatPosition right) noexcept {
  return left.y < right.y;
}

double subtract_position_component(double begin, double end) noexcept {
  return end - begin;
}

RecordPosition subtract_position(RecordPosition begin,
                                 RecordPosition end) noexcept {
  return {subtract_position_component(begin.x, end.x),
          subtract_position_component(begin.y, end.y)};
}

bool record_matches_pair(RecordPairMatch record,
                         RecordBytePair other) noexcept {
  return !record.blocked && record.key.first == other.first &&
         record.key.second == other.second;
}

bool record_fields_differ(const RecordFieldKey& left,
                          const RecordFieldKey& right) noexcept {
  return left != right;
}

bool record_fields_equal(const RecordFieldKey& left,
                         const RecordFieldKey& right) noexcept {
  return left == right;
}

bool animation_bucket(std::uint8_t value) noexcept {
  return value < 10;
}

float animation_time_scale(std::uint8_t index) noexcept {
  return kAnimationTimeScaleTable.value(index);
}

float rarity_time_scale(std::uint8_t rarity) noexcept {
  const auto selected =
      rarity < 8 ? 8u : static_cast<std::uint32_t>(rarity);
  const auto wrapped = static_cast<std::uint8_t>(9u - selected);
  return static_cast<float>(wrapped * 1000.0);
}

}  // namespace florr::client::core

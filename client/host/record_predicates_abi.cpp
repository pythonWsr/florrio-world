#include "host/record_predicates_abi.hpp"

#include "core/record_predicates.hpp"

namespace florr::client::host {
namespace {

struct ReadinessLayout {
  static constexpr std::uint32_t primary = 64;
  static constexpr std::uint32_t secondary = 96;
  static constexpr std::uint32_t flags = 12;
};

struct ScalarFieldLayout {
  static constexpr std::uint32_t signed_byte_9 = 9;
  static constexpr std::uint32_t signed_byte_8 = 8;
  static constexpr std::uint32_t word_12 = 12;
  static constexpr std::uint32_t word_8 = 8;
  static constexpr std::uint32_t second_byte = 1;
  static constexpr std::uint32_t byte_2096 = 2096;
};

struct SelectionLayout {
  static constexpr std::uint32_t word = 0;
  static constexpr std::uint32_t tag = 11;
};

struct NestedPayloadLayout {
  static constexpr std::uint32_t owner_distance = 25347;
  static constexpr std::uint32_t descriptor = 1096;
  static constexpr std::uint32_t payload = 1104;
};

struct FloatPositionLayout {
  static constexpr std::uint32_t x = 8;
  static constexpr std::uint32_t y = 12;
};

struct PositionPairLayout {
  static constexpr std::uint32_t begin_x = 0;
  static constexpr std::uint32_t begin_y = 8;
  static constexpr std::uint32_t end_x = 16;
  static constexpr std::uint32_t end_y = 24;
};

struct PairMatchLayout {
  static constexpr std::uint32_t first = 24;
  static constexpr std::uint32_t second = 25;
  static constexpr std::uint32_t blocked = 27;
};

struct FieldKeyLayout {
  static constexpr std::uint32_t prefix = 0;
  static constexpr std::uint32_t first = 4;
  static constexpr std::uint32_t second = 16;
};

struct AnimationLayout {
  static constexpr std::uint32_t time_scale_index = 5;
  static constexpr std::uint32_t bucket = 104;
};

struct FieldKeyPair {
  core::RecordFieldKey left{};
  core::RecordFieldKey right{};
};

FieldKeyPair read_field_keys(core::LinearMemory memory, std::uint32_t left,
                             std::uint32_t right) noexcept {
  // The ABI reads every field before combining the comparison results.
  FieldKeyPair keys{};
  keys.left.prefix = memory.load<std::uint16_t>(left, FieldKeyLayout::prefix);
  keys.right.prefix = memory.load<std::uint16_t>(right, FieldKeyLayout::prefix);
  keys.left.first = memory.load<std::uint32_t>(left, FieldKeyLayout::first);
  keys.right.first = memory.load<std::uint32_t>(right, FieldKeyLayout::first);
  keys.left.second = memory.load<std::uint32_t>(left, FieldKeyLayout::second);
  keys.right.second = memory.load<std::uint32_t>(right, FieldKeyLayout::second);
  return keys;
}

std::uint8_t read_time_scale_index(core::LinearMemory memory,
                                   std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, AnimationLayout::time_scale_index);
}

}  // namespace

std::uint32_t record_ready_or_flag(core::LinearMemory memory, std::uint32_t,
                                   std::uint32_t record) noexcept {
  const auto primary = memory.load<std::uint32_t>(record, ReadinessLayout::primary);
  const auto primary_flag =
      memory.load<std::uint8_t>(primary, ReadinessLayout::flags);
  if (primary_flag == 0) return core::record_ready_or_flag({primary_flag, 0});
  const auto secondary =
      memory.load<std::uint32_t>(record, ReadinessLayout::secondary);
  const auto secondary_flags =
      memory.load<std::uint8_t>(secondary, ReadinessLayout::flags);
  return core::record_ready_or_flag({primary_flag, secondary_flags});
}

std::uint32_t copy_byte_range(core::LinearMemory memory, std::uint32_t,
                              std::uint32_t source_begin,
                              std::uint32_t source_end,
                              std::uint32_t destination) noexcept {
  // Forward loads and stores are observable when the ABI ranges overlap.
  auto source = source_begin;
  auto target = destination;
  while (source != source_end) {
    const auto value = memory.load<std::uint8_t>(source);
    memory.store<std::uint8_t>(target, 0, value);
    ++source;
    ++target;
  }
  return source_end;
}

std::uint32_t widen_signed_byte_range(core::LinearMemory memory, std::uint32_t,
                                      std::uint32_t source_begin,
                                      std::uint32_t source_end,
                                      std::uint32_t destination) noexcept {
  auto source = source_begin;
  auto target = destination;
  while (source != source_end) {
    const auto value = memory.load<std::int8_t>(source);
    memory.store<std::int32_t>(target, 0, value);
    ++source;
    target += sizeof(std::int32_t);
  }
  return source_end;
}

std::int32_t read_signed_byte_at_9(core::LinearMemory memory,
                                   std::uint32_t record) noexcept {
  return memory.load<std::int8_t>(record, ScalarFieldLayout::signed_byte_9);
}

std::int32_t read_signed_byte_at_8(core::LinearMemory memory,
                                   std::uint32_t record) noexcept {
  return memory.load<std::int8_t>(record, ScalarFieldLayout::signed_byte_8);
}

std::uint32_t read_word_at_12(core::LinearMemory memory,
                              std::uint32_t record) noexcept {
  return memory.load<std::uint32_t>(record, ScalarFieldLayout::word_12);
}

std::uint32_t read_word_at_8(core::LinearMemory memory,
                             std::uint32_t record) noexcept {
  return memory.load<std::uint32_t>(record, ScalarFieldLayout::word_8);
}

std::uint32_t select_byte_or_record(core::LinearMemory, std::uint32_t record,
                                    std::uint32_t value) noexcept {
  const auto selected = core::select_byte_or_record(value);
  return selected ? *selected : record;
}

std::uint32_t select_word_or_pointer(core::LinearMemory memory,
                                     std::uint32_t record) noexcept {
  const auto word = memory.load<std::uint32_t>(record, SelectionLayout::word);
  const auto tag = memory.load<std::uint8_t>(record, SelectionLayout::tag);
  return core::select_word_or_pointer({word, (tag & 0x80u) != 0}).value_or(record);
}

std::uint32_t nested_record_has_payload(core::LinearMemory memory,
                                        std::uint32_t record) noexcept {
  const auto nested =
      memory.load<std::uint32_t>(record - NestedPayloadLayout::owner_distance);
  const auto descriptor =
      memory.load<std::uint32_t>(nested, NestedPayloadLayout::descriptor);
  if (descriptor == 0) return core::nested_record_has_payload({false, 0});
  // This addition is an i32.add in the original ABI, so it wraps before load.
  const auto payload_slot = nested + NestedPayloadLayout::payload;
  const auto payload = memory.load<std::uint32_t>(payload_slot);
  return core::nested_record_has_payload(
      {true, memory.load<std::uint32_t>(payload)});
}

std::uint32_t less_x(core::LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept {
  const auto right_x = memory.load<float>(right, FloatPositionLayout::x);
  const auto left_x = memory.load<float>(left, FloatPositionLayout::x);
  return core::less_x({left_x, 0}, {right_x, 0});
}

std::uint32_t greater_x(core::LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept {
  const auto left_x = memory.load<float>(left, FloatPositionLayout::x);
  const auto right_x = memory.load<float>(right, FloatPositionLayout::x);
  return core::greater_x({left_x, 0}, {right_x, 0});
}

std::uint32_t less_y(core::LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept {
  const auto right_y = memory.load<float>(right, FloatPositionLayout::y);
  const auto left_y = memory.load<float>(left, FloatPositionLayout::y);
  return core::less_y({0, left_y}, {0, right_y});
}

std::uint32_t greater_y(core::LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept {
  const auto left_y = memory.load<float>(left, FloatPositionLayout::y);
  const auto right_y = memory.load<float>(right, FloatPositionLayout::y);
  return core::greater_y({0, left_y}, {0, right_y});
}

void subtract_position(core::LinearMemory memory, std::uint32_t destination,
                       std::uint32_t source, double) noexcept {
  const auto end_x = memory.load<double>(source, PositionPairLayout::end_x);
  const auto begin_x = memory.load<double>(source, PositionPairLayout::begin_x);
  memory.store<double>(destination, 0,
                        core::subtract_position_component(begin_x, end_x));
  const auto end_y = memory.load<double>(source, PositionPairLayout::end_y);
  const auto begin_y = memory.load<double>(source, PositionPairLayout::begin_y);
  memory.store<double>(destination, sizeof(double),
                        core::subtract_position_component(begin_y, end_y));
}

std::uint32_t record_matches_pair(core::LinearMemory memory,
                                  std::uint32_t record,
                                  std::uint32_t pair) noexcept {
  const auto blocked =
      memory.load<std::uint8_t>(record, PairMatchLayout::blocked) != 0;
  if (blocked) return core::record_matches_pair({{}, true}, {});
  // Once unblocked, both byte comparisons evaluate even if the first differs.
  const auto first = memory.load<std::uint8_t>(record, PairMatchLayout::first);
  const auto other_first = memory.load<std::uint8_t>(pair);
  const auto second = memory.load<std::uint8_t>(record, PairMatchLayout::second);
  const auto other_second = memory.load<std::uint8_t>(pair, 1);
  return core::record_matches_pair({{first, second}, false},
                                   {other_first, other_second});
}

std::uint32_t read_second_byte(core::LinearMemory memory, std::uint32_t,
                               std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, ScalarFieldLayout::second_byte);
}

std::uint32_t record_fields_differ(core::LinearMemory memory, std::uint32_t,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept {
  const auto keys = read_field_keys(memory, left, right);
  return core::record_fields_differ(keys.left, keys.right);
}

std::uint32_t record_fields_equal(core::LinearMemory memory, std::uint32_t,
                                  std::uint32_t left,
                                  std::uint32_t right) noexcept {
  const auto keys = read_field_keys(memory, left, right);
  return core::record_fields_equal(keys.left, keys.right);
}

std::uint32_t read_byte_2096(core::LinearMemory memory,
                             std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, ScalarFieldLayout::byte_2096);
}

std::uint32_t animation_bucket(core::LinearMemory memory,
                               std::uint32_t record) noexcept {
  return core::animation_bucket(
      memory.load<std::uint8_t>(record, AnimationLayout::bucket));
}

float animation_time_scale(core::LinearMemory memory,
                           std::uint32_t record) noexcept {
  return core::animation_time_scale(read_time_scale_index(memory, record));
}

float rarity_time_scale(core::LinearMemory memory,
                        std::uint32_t record) noexcept {
  return core::rarity_time_scale(read_time_scale_index(memory, record));
}

}  // namespace florr::client::host

#include "core/record_predicates.hpp"

namespace florr::client::core {

float descriptor_scale_5(LinearMemory memory,
                         std::uint32_t descriptor) noexcept {
  const auto table = memory.load<std::uint8_t>(descriptor, 28) != 0 ? 4422848u
                                                                      : 4422928u;
  const auto index = memory.load<std::uint8_t>(descriptor, 5);
  return static_cast<float>(
      memory.load<double>(table + index * 8u) * 5.0);
}

std::uint32_t record_ready_or_flag(LinearMemory memory, std::uint32_t,
                                   std::uint32_t record) noexcept {
  const auto first = memory.load<std::uint32_t>(record, 64);
  if (memory.load<std::uint8_t>(first, 12) == 0) return 1;
  const auto second = memory.load<std::uint32_t>(record, 96);
  return (memory.load<std::uint8_t>(second, 12) & 16u) == 0;
}

std::uint32_t copy_byte_range(LinearMemory memory, std::uint32_t,
                              std::uint32_t source_begin,
                              std::uint32_t source_end,
                              std::uint32_t destination) noexcept {
  auto source = source_begin;
  auto target = destination;
  while (source != source_end) {
    memory.store<std::uint8_t>(target++, 0, memory.load<std::uint8_t>(source++));
  }
  return source_end;
}

std::uint32_t widen_signed_byte_range(LinearMemory memory, std::uint32_t,
                                      std::uint32_t source_begin,
                                      std::uint32_t source_end,
                                      std::uint32_t destination) noexcept {
  auto source = source_begin;
  auto target = destination;
  while (source != source_end) {
    memory.store<std::int32_t>(target, 0,
                               memory.load<std::int8_t>(source++));
    target += 4;
  }
  return source_end;
}

std::int32_t read_signed_byte_at_9(LinearMemory memory,
                                   std::uint32_t record) noexcept {
  return memory.load<std::int8_t>(record, 9);
}

std::int32_t read_signed_byte_at_8(LinearMemory memory,
                                   std::uint32_t record) noexcept {
  return memory.load<std::int8_t>(record, 8);
}

std::uint32_t read_word_at_12(LinearMemory memory,
                              std::uint32_t record) noexcept {
  return memory.load<std::uint32_t>(record, 12);
}

std::uint32_t read_word_at_8(LinearMemory memory,
                             std::uint32_t record) noexcept {
  return memory.load<std::uint32_t>(record, 8);
}

std::uint32_t select_byte_or_record(LinearMemory memory, std::uint32_t record,
                                    std::uint32_t value) noexcept {
  return (value & 0x80u) != 0 ? record : (value & 0xffu);
}

std::uint32_t select_word_or_pointer(LinearMemory memory,
                                     std::uint32_t record) noexcept {
  const auto word = memory.load<std::uint32_t>(record);
  const auto bit = (memory.load<std::uint8_t>(record, 11) & 0x80u) >> 7;
  return bit != 0 ? word : record;
}

std::uint32_t nested_record_has_payload(LinearMemory memory,
                                        std::uint32_t record) noexcept {
  const auto nested = memory.load<std::uint32_t>(record - 25347u);
  const auto descriptor = memory.load<std::uint32_t>(nested, 1096);
  if (descriptor == 0) return 0;
  const auto payload = memory.load<std::uint32_t>(nested, 1104);
  return memory.load<std::uint32_t>(payload) != 0;
}

std::uint32_t less_x(LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept {
  return memory.load<float>(right, 8) < memory.load<float>(left, 8);
}

std::uint32_t greater_x(LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept {
  return memory.load<float>(left, 8) < memory.load<float>(right, 8);
}

std::uint32_t less_y(LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept {
  return memory.load<float>(right, 12) < memory.load<float>(left, 12);
}

std::uint32_t greater_y(LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept {
  return memory.load<float>(left, 12) < memory.load<float>(right, 12);
}

void subtract_position(LinearMemory memory, std::uint32_t destination,
                       std::uint32_t source, double) noexcept {
  memory.store<double>(destination, 0, memory.load<double>(source, 16) -
                                          memory.load<double>(source));
  memory.store<double>(destination, 8, memory.load<double>(source, 24) -
                                          memory.load<double>(source, 8));
}

std::uint32_t record_matches_pair(LinearMemory memory, std::uint32_t record,
                                  std::uint32_t pair) noexcept {
  if (memory.load<std::uint8_t>(record, 27) != 0) return 0;
  return memory.load<std::uint8_t>(record, 24) == memory.load<std::uint8_t>(pair) &&
         memory.load<std::uint8_t>(record, 25) ==
             memory.load<std::uint8_t>(pair, 1);
}

std::uint32_t read_second_byte(LinearMemory memory, std::uint32_t,
                               std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 1);
}

std::uint32_t record_fields_differ(LinearMemory memory, std::uint32_t,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept {
  return memory.load<std::uint16_t>(left) != memory.load<std::uint16_t>(right) ||
         memory.load<std::uint32_t>(left, 4) != memory.load<std::uint32_t>(right, 4) ||
         memory.load<std::uint32_t>(left, 16) != memory.load<std::uint32_t>(right, 16);
}

std::uint32_t record_fields_equal(LinearMemory memory, std::uint32_t,
                                  std::uint32_t left,
                                  std::uint32_t right) noexcept {
  return memory.load<std::uint16_t>(left) == memory.load<std::uint16_t>(right) &&
         memory.load<std::uint32_t>(left, 4) == memory.load<std::uint32_t>(right, 4) &&
         memory.load<std::uint32_t>(left, 16) == memory.load<std::uint32_t>(right, 16);
}

std::uint32_t read_byte_2096(LinearMemory memory,
                             std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 2096);
}

std::uint32_t animation_bucket(LinearMemory memory,
                               std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 104) < 10;
}

float animation_time_scale(LinearMemory memory,
                           std::uint32_t record) noexcept {
  const auto index = memory.load<std::uint8_t>(record, 5);
  return memory.load<float>(4533952u + (index << 2));
}

float rarity_time_scale(LinearMemory memory,
                        std::uint32_t record) noexcept {
  const auto value = memory.load<std::uint8_t>(record, 5);
  const auto selected = value < 8 ? 8u : value;
  return static_cast<float>((9u - selected) * 1000.0);
}

}  // namespace florr::client::core

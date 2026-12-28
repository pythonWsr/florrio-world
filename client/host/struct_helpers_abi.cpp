#include "host/struct_helpers_abi.hpp"

#include <cstdint>

namespace florr::client::core {
namespace {

WordPair load_word_pair(LinearMemory memory, std::uint32_t address,
                        std::uint32_t offset = 0) noexcept {
  const auto bits = memory.load<std::uint64_t>(address, offset);
  return {static_cast<std::uint32_t>(bits),
          static_cast<std::uint32_t>(bits >> 32)};
}

void store_word_pair(LinearMemory memory, std::uint32_t address,
                     WordPair value, std::uint32_t offset = 0) noexcept {
  const auto bits = static_cast<std::uint64_t>(value.low) |
                    (static_cast<std::uint64_t>(value.high) << 32);
  memory.store<std::uint64_t>(address, offset, bits);
}

}  // namespace

std::uint32_t load_u32(LinearMemory memory, std::uint32_t address) noexcept {
  return read_u32_le(memory.region(address, 4));
}

std::uint32_t load_u24(LinearMemory memory, std::uint32_t address) noexcept {
  return read_u24_le(memory.region(address, 3));
}

std::uint32_t load_u16(LinearMemory memory, std::uint32_t address) noexcept {
  return read_u16_le(memory.region(address, 2));
}

std::uint32_t read_nested_plus_4(LinearMemory memory, std::uint32_t address,
                                 std::uint32_t) noexcept {
  const auto holder = memory.load<std::uint32_t>(address);
  const auto value = memory.load<std::uint32_t>(holder);
  return memory.load<std::uint32_t>(value, 4);
}

std::uint32_t indexed_record_address(LinearMemory, std::uint32_t base,
                                     std::uint32_t index) noexcept {
  constexpr std::uint32_t record_stride = 16;
  constexpr std::uint32_t value_offset = 8;
  return base + index * record_stride + value_offset;
}

void copy_nested_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t base, std::uint32_t) noexcept {
  const auto holder = memory.load<std::uint32_t>(base);
  const auto source = memory.load<std::uint32_t>(holder, 8);
  store_word_pair(memory, destination, copy_word_pair(load_word_pair(memory, source)));
}

std::uint32_t store_argument_return_three(
    LinearMemory memory, std::uint32_t, std::uint32_t, std::uint32_t value,
    std::uint32_t, std::uint32_t destination) noexcept {
  const auto stored = store_argument(value);
  memory.store<std::uint32_t>(destination, 0, stored.value);
  return stored.status;
}

float read_nested_f32(LinearMemory memory, std::uint32_t base,
                      std::uint32_t) noexcept {
  const auto holder = memory.load<std::uint32_t>(base);
  return memory.load<float>(memory.load<std::uint32_t>(holder));
}

void write_tagged_eleven(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t, std::uint32_t) noexcept {
  const auto value = tagged_eleven();
  memory.store<std::uint8_t>(destination, 4, value.present ? 1 : 0);
  memory.store<float>(destination, 0, value.value);
}

void copy_two_words(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t, std::uint32_t source) noexcept {
  store_word_pair(memory, destination, copy_word_pair(load_word_pair(memory, source)));
  store_word_pair(memory, destination,
                  copy_word_pair(load_word_pair(memory, source, 8)), 8);
}

std::uint32_t equal_loaded_words(LinearMemory memory, std::uint32_t,
                                 std::uint32_t left,
                                 std::uint32_t right) noexcept {
  return equal_word(memory.load<std::uint32_t>(left),
                    memory.load<std::uint32_t>(right));
}

std::uint32_t read_byte_628(LinearMemory memory,
                            std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address, 628);
}

std::uint32_t read_byte_629(LinearMemory memory,
                            std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address, 629);
}

std::uint32_t read_byte_632(LinearMemory memory,
                            std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address, 632);
}

std::uint32_t read_byte_1801(LinearMemory memory,
                             std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address, 1801);
}

std::uint32_t greater_than_point_9999(
    LinearMemory memory, std::uint32_t, std::uint32_t address) noexcept {
  return greater_than_point_9999(memory.load<float>(address));
}

std::uint32_t equal_two_bytes(LinearMemory memory, std::uint32_t,
                              std::uint32_t left,
                              std::uint32_t right) noexcept {
  const auto left_first = memory.load<std::uint8_t>(left);
  const auto right_first = memory.load<std::uint8_t>(right);
  const BytePair left_pair{left_first, memory.load<std::uint8_t>(left, 1)};
  const BytePair right_pair{right_first, memory.load<std::uint8_t>(right, 1)};
  return equal_bytes({left_pair.first, left_pair.second},
                     {right_pair.first, right_pair.second});
}

void clear_edge_bytes(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t, std::uint32_t) noexcept {
  const auto cleared = clear_edges({});
  memory.store<std::uint8_t>(destination, 3, cleared.last);
  memory.store<std::uint8_t>(destination, 0, cleared.first);
}

void copy_u16(LinearMemory memory, std::uint32_t destination, std::uint32_t,
              std::uint32_t source) noexcept {
  memory.store<std::uint16_t>(destination, 0,
                              copy_u16(memory.load<std::uint16_t>(source)));
}

std::uint32_t select_record_or_zero(LinearMemory memory,
                                    std::uint32_t record,
                                    std::uint32_t other) noexcept {
  const auto selected = memory.load<std::uint32_t>(record, 28);
  const auto second = memory.load<std::uint8_t>(record, 25);
  const auto other_second = memory.load<std::uint8_t>(other, 1);
  const auto first = memory.load<std::uint8_t>(record, 24);
  const auto other_first = memory.load<std::uint8_t>(other);
  return select_record_or_zero(PairMatchRecord{{first, second}, selected},
                               {other_first, other_second});
}

void copy_u32(LinearMemory memory, std::uint32_t, std::uint32_t destination,
              std::uint32_t source) noexcept {
  memory.store<std::uint32_t>(destination, 0,
                              copy_u32(memory.load<std::uint32_t>(source)));
}

std::uint32_t unequal_loaded_words(LinearMemory memory, std::uint32_t,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept {
  return unequal_word(memory.load<std::uint32_t>(left),
                      memory.load<std::uint32_t>(right));
}

void write_six_and_copy_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t, std::uint32_t source) noexcept {
  const auto value = tagged_six(load_word_pair(memory, source));
  store_word_pair(memory, destination, value.words, 8);
  memory.store<std::uint32_t>(destination, 0, value.tag);
}

float read_f32_field(LinearMemory memory, std::uint32_t,
                     std::uint32_t address) noexcept {
  return memory.load<float>(address);
}

float read_f32_or_90(LinearMemory memory, std::uint32_t,
                     std::uint32_t address) noexcept {
  const auto value = memory.load<float>(address, 40);
  const auto present = memory.load<std::uint8_t>(address, 44) != 0;
  return read_f32_or_90(OptionalFloat{value, present});
}

void copy_record_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t, std::uint32_t record) noexcept {
  const auto selected = memory.load<std::uint8_t>(record, 44) != 0;
  const auto pair = load_word_pair(memory, record + (selected ? 32u : 16u));
  const auto value = copy_record_word_pair(ConditionalWordPair{
      selected, selected ? WordPair{} : pair, selected ? pair : WordPair{}});
  store_word_pair(memory, destination, value);
}

void copy_selected_word_pair_plus_4(
    LinearMemory memory, std::uint32_t destination, std::uint32_t owner,
    std::uint32_t record) noexcept {
  const auto owner_record = memory.load<std::uint32_t>(owner);
  const auto owner_source = memory.load<std::uint32_t>(owner_record, 4);
  const auto selected = memory.load<std::uint8_t>(record, 12) != 0;
  const auto pair = load_word_pair(memory, selected ? record + 4 : owner_source);
  const auto value = copy_selected_word_pair_plus_4(OwnerWordPairSelection{
      selected, selected ? pair : WordPair{}, selected ? WordPair{} : pair});
  store_word_pair(memory, destination, value);
}

void copy_selected_word_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t owner,
                             std::uint32_t record) noexcept {
  const auto owner_record = memory.load<std::uint32_t>(owner);
  const auto owner_source = memory.load<std::uint32_t>(owner_record);
  const auto selected = memory.load<std::uint8_t>(record, 12) != 0;
  const auto pair = load_word_pair(memory, selected ? record + 4 : owner_source);
  const auto value = copy_selected_word_pair(OwnerWordPairSelection{
      selected, selected ? pair : WordPair{}, selected ? WordPair{} : pair});
  store_word_pair(memory, destination, value);
}

std::uint32_t read_field_plus_8(LinearMemory memory, std::uint32_t,
                                std::uint32_t address) noexcept {
  return memory.load<std::uint32_t>(address, 8);
}

std::int32_t constant_minus_two(LinearMemory, std::uint32_t,
                                std::uint32_t) noexcept {
  return core::constant_minus_two();
}

std::uint32_t equal_first_bytes(LinearMemory memory, std::uint32_t,
                                std::uint32_t left,
                                std::uint32_t right) noexcept {
  return equal_first_bytes(memory.load<std::uint8_t>(left),
                           memory.load<std::uint8_t>(right));
}

}  // namespace florr::client::core

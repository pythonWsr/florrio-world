#include "core/struct_helpers.hpp"

namespace florr::client::core {

std::uint32_t load_u32(LinearMemory memory, std::uint32_t address) noexcept {
  return memory.load<std::uint32_t>(address);
}

std::uint32_t load_u24(LinearMemory memory, std::uint32_t address) noexcept {
  const auto low = memory.load<std::uint16_t>(address);
  const auto high = memory.load<std::uint8_t>(address, 2);
  return static_cast<std::uint32_t>(low) |
         (static_cast<std::uint32_t>(high) << 16);
}

std::uint32_t load_u16(LinearMemory memory, std::uint32_t address) noexcept {
  return memory.load<std::uint16_t>(address);
}

std::uint32_t read_nested_plus_4(LinearMemory memory, std::uint32_t address,
                                 std::uint32_t) noexcept {
  return memory.load<std::uint32_t>(
      memory.load<std::uint32_t>(memory.load<std::uint32_t>(address)), 4);
}

std::uint32_t indexed_record_address(LinearMemory, std::uint32_t base,
                                     std::uint32_t index) noexcept {
  return base + index * 16u + 8u;
}

void copy_nested_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t base, std::uint32_t) noexcept {
  const auto source = memory.load<std::uint32_t>(memory.load<std::uint32_t>(base),
                                                 8);
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(source));
}

std::uint32_t store_argument_return_three(
    LinearMemory memory, std::uint32_t, std::uint32_t, std::uint32_t value,
    std::uint32_t, std::uint32_t destination) noexcept {
  memory.store<std::uint32_t>(destination, 0, value);
  return 3;
}

float read_nested_f32(LinearMemory memory, std::uint32_t base,
                      std::uint32_t) noexcept {
  return memory.load<float>(memory.load<std::uint32_t>(memory.load<std::uint32_t>(
      base)));
}

void write_tagged_eleven(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint32_t>(destination, 0, 0x41300000u);
  memory.store<std::uint8_t>(destination, 4, 1);
}

void copy_two_words(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t source, std::uint32_t) noexcept {
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(source));
  memory.store<std::uint64_t>(destination, 8,
                              memory.load<std::uint64_t>(source, 8));
}

std::uint32_t equal_loaded_words(LinearMemory memory, std::uint32_t,
                                 std::uint32_t left,
                                 std::uint32_t right) noexcept {
  return memory.load<std::uint32_t>(left) == memory.load<std::uint32_t>(right);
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

std::uint32_t greater_than_point_9999(LinearMemory memory, std::uint32_t,
                                      std::uint32_t address) noexcept {
  return static_cast<double>(memory.load<float>(address)) >
         0x1.fff2e48e8a71ep-1;
}

std::uint32_t equal_two_bytes(LinearMemory memory, std::uint32_t,
                              std::uint32_t left,
                              std::uint32_t right) noexcept {
  return memory.load<std::uint8_t>(left) == memory.load<std::uint8_t>(right) &&
         memory.load<std::uint8_t>(left, 1) ==
             memory.load<std::uint8_t>(right, 1);
}

void clear_edge_bytes(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(destination, 3, 0);
  memory.store<std::uint8_t>(destination, 0, 0);
}

void copy_u16(LinearMemory memory, std::uint32_t destination, std::uint32_t,
              std::uint32_t source) noexcept {
  memory.store<std::uint16_t>(destination, 0,
                              memory.load<std::uint16_t>(source));
}

std::uint32_t select_record_or_zero(LinearMemory memory,
                                    std::uint32_t record,
                                    std::uint32_t other) noexcept {
  const bool first_matches =
      memory.load<std::uint8_t>(record, 25) ==
      memory.load<std::uint8_t>(other, 1);
  const bool second_matches =
      memory.load<std::uint8_t>(record, 24) ==
      memory.load<std::uint8_t>(other);
  return second_matches && first_matches
             ? memory.load<std::uint32_t>(record, 28)
             : 0;
}

void copy_u32(LinearMemory memory, std::uint32_t, std::uint32_t destination,
              std::uint32_t source) noexcept {
  memory.store<std::uint32_t>(destination, 0,
                              memory.load<std::uint32_t>(source));
}

std::uint32_t unequal_loaded_words(LinearMemory memory, std::uint32_t,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept {
  return memory.load<std::uint32_t>(left) != memory.load<std::uint32_t>(right);
}

void write_six_and_copy_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t, std::uint32_t source) noexcept {
  memory.store<std::uint64_t>(destination, 8,
                              memory.load<std::uint64_t>(source));
  memory.store<std::uint32_t>(destination, 0, 6);
}

float read_f32_field(LinearMemory memory, std::uint32_t,
                     std::uint32_t address) noexcept {
  return memory.load<float>(address);
}

float read_f32_or_90(LinearMemory memory, std::uint32_t,
                     std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address, 44) != 0
             ? memory.load<float>(address, 40)
             : 90.0f;
}

void copy_record_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t, std::uint32_t record) noexcept {
  const auto source = record +
                      (memory.load<std::uint8_t>(record, 44) != 0 ? 32u : 16u);
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(source));
}

void copy_selected_word_pair_plus_4(LinearMemory memory,
                                    std::uint32_t destination,
                                    std::uint32_t owner,
                                    std::uint32_t record) noexcept {
  const auto owner_record = memory.load<std::uint32_t>(owner);
  const auto selected = memory.load<std::uint8_t>(record, 12) != 0
                            ? record + 4
                            : memory.load<std::uint32_t>(owner_record, 4);
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(selected));
}

void copy_selected_word_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t owner,
                             std::uint32_t record) noexcept {
  const auto owner_record = memory.load<std::uint32_t>(owner);
  const auto selected = memory.load<std::uint8_t>(record, 12) != 0
                            ? record + 4
                            : memory.load<std::uint32_t>(owner_record);
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(selected));
}

std::uint32_t read_field_plus_8(LinearMemory memory, std::uint32_t,
                                std::uint32_t address) noexcept {
  return memory.load<std::uint32_t>(address, 8);
}

std::int32_t constant_minus_two(LinearMemory, std::uint32_t,
                                std::uint32_t) noexcept {
  return -2;
}

std::uint32_t equal_first_bytes(LinearMemory memory, std::uint32_t,
                                std::uint32_t left,
                                std::uint32_t right) noexcept {
  return memory.load<std::uint8_t>(left) == memory.load<std::uint8_t>(right);
}

}  // namespace florr::client::core

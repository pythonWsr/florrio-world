#include "core/storage_helpers.hpp"

namespace florr::client::core {

void initialize_invalid_record(LinearMemory memory, std::uint32_t destination,
                               std::uint32_t, std::uint32_t,
                               std::uint32_t) noexcept {
  memory.store<std::uint64_t>(destination, 8, ~std::uint64_t{});
  memory.store<std::uint64_t>(destination, 0, 0);
}

void initialize_invalid_record_with_payload(
    LinearMemory memory, std::uint32_t destination, std::uint32_t,
    std::int64_t, std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint64_t>(destination, 8, ~std::uint64_t{});
  memory.store<std::uint64_t>(destination, 0, 0);
}

std::uint32_t return_first_argument(std::uint32_t value, std::uint32_t,
                                    std::uint32_t) noexcept {
  return value;
}

std::uint32_t store_word_at_32_return_zero(LinearMemory memory, std::uint32_t,
                                           std::uint32_t destination,
                                           std::uint32_t source) noexcept {
  memory.store<std::uint32_t>(destination, 32, memory.load<std::uint32_t>(source));
  return 0;
}

std::uint32_t read_first_byte(LinearMemory memory,
                              std::uint32_t address) noexcept {
  return memory.load<std::uint8_t>(address);
}

std::uint32_t set_record_active(LinearMemory memory, std::uint32_t record,
                                std::uint32_t) noexcept {
  memory.store<std::uint32_t>(record, 96, 1);
  return 0;
}

std::uint32_t read_nested_word_plus_8(LinearMemory memory,
                                      std::uint32_t record) noexcept {
  return memory.load<std::uint32_t>(memory.load<std::uint32_t>(record, 96), 8);
}

void clear_six_words(LinearMemory memory, std::uint32_t record) noexcept {
  for (const std::uint32_t offset : {8u, 48u, 40u, 32u, 24u, 16u}) {
    memory.store<std::uint64_t>(record, offset, 0);
  }
}

void clear_byte_edges_12(LinearMemory memory, std::uint32_t record,
                         std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(record, 12, 0);
  memory.store<std::uint8_t>(record, 0, 0);
}

void clear_byte_edges_8(LinearMemory memory, std::uint32_t record,
                        std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(record, 8, 0);
  memory.store<std::uint8_t>(record, 0, 0);
}

void copy_record_tail(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t source) noexcept {
  memory.store<std::uint64_t>(destination, 0, memory.load<std::uint64_t>(source, 1804));
  memory.store<std::uint32_t>(destination, 8, memory.load<std::uint32_t>(source, 1812));
}

std::uint32_t record_tail_is_kind_two(LinearMemory memory,
                                      std::uint32_t record) noexcept {
  const auto pointer = memory.load<std::uint32_t>(record, 1816);
  return pointer != 0 && memory.load<std::uint8_t>(pointer, 104) == 2;
}

void reset_byte_372(LinearMemory memory, std::uint32_t record) noexcept {
  if (memory.load<std::uint8_t>(record, 372) != 0) {
    memory.store<std::uint8_t>(record, 372, 0);
  }
}

std::uint32_t record_payload_plus_3352(std::uint32_t record) noexcept {
  return record + 3352;
}

void reset_payload_byte_3328(LinearMemory memory,
                             std::uint32_t record) noexcept {
  const auto payload = memory.load<std::uint32_t>(record, 672);
  if (memory.load<std::uint8_t>(payload, 3328) != 0) {
    memory.store<std::uint8_t>(payload, 3328, 0);
  }
}

void move_record_with_reset(LinearMemory memory, std::uint32_t destination,
                            std::uint32_t source) noexcept {
  memory.store<std::uint64_t>(destination, 0, memory.load<std::uint64_t>(source));
  memory.store<std::uint64_t>(destination, 5, memory.load<std::uint64_t>(source, 5));
  const auto value = memory.load<std::uint32_t>(source, 16);
  memory.store<std::uint32_t>(source, 16, 0);
  memory.store<std::uint32_t>(destination, 16, value);
}

void reset_byte_1928(LinearMemory memory, std::uint32_t record) noexcept {
  if (memory.load<std::uint8_t>(record, 1928) != 0) {
    memory.store<std::uint8_t>(record, 1928, 0);
  }
}

void store_negative_thousand(LinearMemory memory, std::uint32_t,
                             std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, -1000);
}

void copy_word_to_40_with_negative_991(LinearMemory memory,
                                       std::uint32_t source,
                                       std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, -991);
  memory.store<std::uint32_t>(destination, 40,
                              memory.load<std::uint32_t>(source, 4));
}

void store_negative_992(LinearMemory memory, std::uint32_t,
                        std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, -992);
}

void reset_bytes_1664_and_976(LinearMemory memory,
                              std::uint32_t record) noexcept {
  if (memory.load<std::uint8_t>(record, 1664) != 0) {
    memory.store<std::uint8_t>(record, 1664, 0);
    if (memory.load<std::uint8_t>(record, 976) != 0) {
      memory.store<std::uint8_t>(record, 976, 0);
    }
  }
}

void copy_effect_record(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source) noexcept {
  memory.store<std::uint64_t>(destination, 0, memory.load<std::uint64_t>(source));
  memory.store<std::uint64_t>(destination, 22,
                              memory.load<std::uint64_t>(source, 22));
  memory.store<std::uint64_t>(destination, 16,
                              memory.load<std::uint64_t>(source, 16));
  memory.store<std::uint64_t>(destination, 8,
                              memory.load<std::uint64_t>(source, 8));
  memory.store<std::uint8_t>(destination, 30, 1);
}

void clear_two_leading_bytes(LinearMemory memory, std::uint32_t record,
                             std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(record, 4, 0);
  memory.store<std::uint8_t>(record, 0, 0);
}

void clear_two_leading_bytes_alt(LinearMemory memory, std::uint32_t record,
                                 std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint8_t>(record, 4, 0);
  memory.store<std::uint8_t>(record, 0, 0);
}

void clear_three_words(LinearMemory memory, std::uint32_t record,
                       std::uint32_t, std::uint32_t) noexcept {
  memory.store<std::uint64_t>(record, 0, 0);
  memory.store<std::uint64_t>(record, 16, 0);
  memory.store<std::uint64_t>(record, 8, 0);
}

void initialize_small_color_record(LinearMemory memory, std::uint32_t record,
                                   std::uint32_t) noexcept {
  memory.store<std::uint8_t>(record, 2, 56);
  memory.store<std::uint16_t>(record, 0, 14479);
}

void clear_byte_48(LinearMemory memory, std::uint32_t record) noexcept {
  memory.store<std::uint8_t>(record, 48, 0);
}

}  // namespace florr::client::core

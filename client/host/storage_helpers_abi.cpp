#include "host/storage_helpers_abi.hpp"

#include <array>

namespace florr::client::core {
namespace {

struct StorageLayout {
  static constexpr std::uint32_t invalid_marker = 8;
  static constexpr std::uint32_t assigned_word = 32;
  static constexpr std::uint32_t active = 96;
  static constexpr std::uint32_t nested_word = 8;
  static constexpr std::array<std::uint32_t, 6> six_words{8, 48, 40, 32, 24, 16};
  static constexpr std::uint32_t byte_edge_12 = 12;
  static constexpr std::uint32_t byte_edge_8 = 8;
  static constexpr std::uint32_t tail_words = 1804;
  static constexpr std::uint32_t tail_value = 1812;
  static constexpr std::uint32_t tail_pointer = 1816;
  static constexpr std::uint32_t tail_kind = 104;
  static constexpr std::uint32_t flag_372 = 372;
  static constexpr std::uint32_t projected_payload = 3352;
  static constexpr std::uint32_t payload_pointer = 672;
  static constexpr std::uint32_t payload_flag = 3328;
  static constexpr std::uint32_t moved_fields_tail = 5;
  static constexpr std::uint32_t moved_value = 16;
  static constexpr std::uint32_t flag_1928 = 1928;
  static constexpr std::uint32_t tagged_source = 4;
  static constexpr std::uint32_t tagged_value = 40;
  static constexpr std::uint32_t primary_flag = 1664;
  static constexpr std::uint32_t secondary_flag = 976;
  static constexpr std::array<std::uint32_t, 4> effect_words{0, 22, 16, 8};
  static constexpr std::uint32_t effect_active = 30;
  static constexpr std::uint32_t leading_byte_edge = 4;
  static constexpr std::array<std::uint32_t, 3> three_words{0, 16, 8};
  static constexpr std::uint32_t color_last = 2;
  static constexpr std::uint32_t flag_48 = 48;
};

void write_invalid_record(LinearMemory memory,
                          std::uint32_t destination) noexcept {
  const auto record = invalid_storage_record();
  memory.store<std::int64_t>(destination, StorageLayout::invalid_marker,
                             record.marker);
  memory.store<std::uint64_t>(destination, 0, record.value);
}

void clear_edges(LinearMemory memory, std::uint32_t record,
                  std::uint32_t last) noexcept {
  const auto edges = cleared_storage_edges();
  memory.store<std::uint8_t>(record, last, edges.last);
  memory.store<std::uint8_t>(record, 0, edges.first);
}

void reset_flag(LinearMemory memory, std::uint32_t record,
                 std::uint32_t field) noexcept {
  auto flag = memory.load<std::uint8_t>(record, field);
  if (reset_storage_flag(flag)) {
    memory.store<std::uint8_t>(record, field, flag);
  }
}

}  // namespace

void initialize_invalid_record(LinearMemory memory, std::uint32_t destination,
                               std::uint32_t, std::uint32_t,
                               std::uint32_t) noexcept {
  write_invalid_record(memory, destination);
}

void initialize_invalid_record_with_payload(
    LinearMemory memory, std::uint32_t destination, std::uint32_t,
    std::int64_t, std::uint32_t, std::uint32_t) noexcept {
  write_invalid_record(memory, destination);
}

std::uint32_t return_first_argument(std::uint32_t value, std::uint32_t,
                                    std::uint32_t) noexcept {
  return return_first_argument(value);
}

std::uint32_t store_word_at_32_return_zero(
    LinearMemory memory, std::uint32_t, std::uint32_t destination,
    std::uint32_t source) noexcept {
  const auto assignment =
      assign_storage_word(memory.load<std::uint32_t>(source));
  memory.store<std::uint32_t>(destination, StorageLayout::assigned_word,
                              assignment.value);
  return assignment.result;
}

std::uint32_t read_first_byte(LinearMemory memory,
                              std::uint32_t address) noexcept {
  return read_first_byte(memory.region(address, 1));
}

std::uint32_t set_record_active(LinearMemory memory, std::uint32_t record,
                                std::uint32_t) noexcept {
  ActiveStorageRecord state;
  const auto result = activate_storage_record(state);
  memory.store<std::uint32_t>(record, StorageLayout::active,
                              state.active ? 1u : 0u);
  return result;
}

std::uint32_t read_nested_word_plus_8(LinearMemory memory,
                                      std::uint32_t record) noexcept {
  const auto nested = memory.load<std::uint32_t>(record, StorageLayout::active);
  return nested_storage_word(
      {memory.load<std::uint32_t>(nested, StorageLayout::nested_word)});
}

void clear_six_words(LinearMemory memory, std::uint32_t record) noexcept {
  const auto words = cleared_six_storage_words();
  for (std::size_t index = 0; index < words.size(); ++index) {
    memory.store<std::uint64_t>(record, StorageLayout::six_words[index],
                                words[index]);
  }
}

void clear_byte_edges_12(LinearMemory memory, std::uint32_t record,
                         std::uint32_t, std::uint32_t) noexcept {
  clear_edges(memory, record, StorageLayout::byte_edge_12);
}

void clear_byte_edges_8(LinearMemory memory, std::uint32_t record,
                        std::uint32_t, std::uint32_t) noexcept {
  clear_edges(memory, record, StorageLayout::byte_edge_8);
}

void copy_record_tail(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t source) noexcept {
  // Decode each field only when the ABI reads it: overlapping records can make
  // the first write visible to the next read.
  memory.store<std::uint64_t>(
      destination, 0,
      memory.load<std::uint64_t>(source, StorageLayout::tail_words));
  memory.store<std::uint32_t>(
      destination, 8,
      memory.load<std::uint32_t>(source, StorageLayout::tail_value));
}

std::uint32_t record_tail_is_kind_two(LinearMemory memory,
                                      std::uint32_t record) noexcept {
  const auto pointer =
      memory.load<std::uint32_t>(record, StorageLayout::tail_pointer);
  if (pointer == 0) return record_tail_is_kind_two(std::nullopt) ? 1u : 0u;
  return record_tail_is_kind_two(
             memory.load<std::uint8_t>(pointer, StorageLayout::tail_kind))
             ? 1u
             : 0u;
}

void reset_byte_372(LinearMemory memory, std::uint32_t record) noexcept {
  reset_flag(memory, record, StorageLayout::flag_372);
}

std::uint32_t record_payload_plus_3352(std::uint32_t record) noexcept {
  return record + StorageLayout::projected_payload;
}

void reset_payload_byte_3328(LinearMemory memory,
                             std::uint32_t record) noexcept {
  const auto payload =
      memory.load<std::uint32_t>(record, StorageLayout::payload_pointer);
  reset_flag(memory, payload, StorageLayout::payload_flag);
}

void move_record_with_reset(LinearMemory memory, std::uint32_t destination,
                            std::uint32_t source) noexcept {
  memory.store<std::uint64_t>(destination, 0,
                              memory.load<std::uint64_t>(source));
  memory.store<std::uint64_t>(
      destination, StorageLayout::moved_fields_tail,
      memory.load<std::uint64_t>(source, StorageLayout::moved_fields_tail));
  const auto value =
      memory.load<std::uint32_t>(source, StorageLayout::moved_value);
  memory.store<std::uint32_t>(source, StorageLayout::moved_value, 0);
  memory.store<std::uint32_t>(destination, StorageLayout::moved_value, value);
}

void reset_byte_1928(LinearMemory memory, std::uint32_t record) noexcept {
  reset_flag(memory, record, StorageLayout::flag_1928);
}

void store_negative_thousand(LinearMemory memory, std::uint32_t,
                             std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, kStorageNegativeThousand);
}

void copy_word_to_40_with_negative_991(LinearMemory memory,
                                       std::uint32_t source,
                                       std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, kStorageNegative991);
  const auto record = negative_991_storage_word(
      memory.load<std::uint32_t>(source, StorageLayout::tagged_source));
  memory.store<std::uint32_t>(destination, StorageLayout::tagged_value,
                              record.value);
}

void store_negative_992(LinearMemory memory, std::uint32_t,
                        std::uint32_t destination) noexcept {
  memory.store<std::int32_t>(destination, 0, kStorageNegative992);
}

void reset_bytes_1664_and_976(LinearMemory memory,
                              std::uint32_t record) noexcept {
  auto primary = memory.load<std::uint8_t>(record, StorageLayout::primary_flag);
  if (!reset_storage_flag(primary)) return;
  memory.store<std::uint8_t>(record, StorageLayout::primary_flag, primary);
  reset_flag(memory, record, StorageLayout::secondary_flag);
}

void copy_effect_record(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source) noexcept {
  for (const auto field : StorageLayout::effect_words) {
    memory.store<std::uint64_t>(destination, field,
                                memory.load<std::uint64_t>(source, field));
  }
  memory.store<std::uint8_t>(destination, StorageLayout::effect_active, 1);
}

void clear_two_leading_bytes(LinearMemory memory, std::uint32_t record,
                             std::uint32_t, std::uint32_t) noexcept {
  clear_edges(memory, record, StorageLayout::leading_byte_edge);
}

void clear_two_leading_bytes_alt(LinearMemory memory, std::uint32_t record,
                                 std::uint32_t, std::uint32_t) noexcept {
  clear_edges(memory, record, StorageLayout::leading_byte_edge);
}

void clear_three_words(LinearMemory memory, std::uint32_t record,
                       std::uint32_t, std::uint32_t) noexcept {
  const auto words = cleared_three_storage_words();
  for (std::size_t index = 0; index < words.size(); ++index) {
    memory.store<std::uint64_t>(record, StorageLayout::three_words[index],
                                words[index]);
  }
}

void initialize_small_color_record(LinearMemory memory, std::uint32_t record,
                                   std::uint32_t) noexcept {
  const auto color = small_storage_color();
  memory.store<std::uint8_t>(record, StorageLayout::color_last,
                             color.channels.back());
  const auto first_channels =
      static_cast<std::uint16_t>(color.channels[0]) |
      static_cast<std::uint16_t>(color.channels[1]) << 8;
  memory.store<std::uint16_t>(record, 0, first_channels);
}

void clear_byte_48(LinearMemory memory, std::uint32_t record) noexcept {
  memory.store<std::uint8_t>(record, StorageLayout::flag_48, 0);
}

}  // namespace florr::client::core

#include "host/struct_helpers_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace core = florr::client::core;

namespace {

void legacy_readers_and_writers_delegate_to_typed_helpers() {
  std::array<std::byte, 4096> bytes{};
  const core::LinearMemory memory(bytes);
  memory.store<std::uint8_t>(0, 0, 0x78);
  memory.store<std::uint8_t>(0, 1, 0x56);
  memory.store<std::uint8_t>(0, 2, 0x34);
  memory.store<std::uint8_t>(0, 3, 0x12);
  assert(core::load_u16(memory, 0) == 0x5678u);
  assert(core::load_u24(memory, 0) == 0x345678u);
  assert(core::load_u32(memory, 0) == 0x12345678u);

  assert(core::indexed_record_address(memory, 100, 2) == 140u);
  assert(core::store_argument_return_three(memory, 0, 0, 55, 0, 16) == 3u);
  assert(memory.load<std::uint32_t>(16) == 55u);
  core::write_tagged_eleven(memory, 32, 0, 0);
  assert(memory.load<float>(32) == 11.0f);
  assert(memory.load<std::uint8_t>(32, 4) == 1u);
  core::write_six_and_copy_pair(memory, 48, 0, 32);
  assert(memory.load<std::uint32_t>(48) == 6u);
  assert(memory.load<float>(56) == 11.0f);
}

void legacy_field_and_selection_helpers_preserve_layout() {
  std::array<std::byte, 8192> bytes{};
  const core::LinearMemory memory(bytes);
  constexpr std::uint32_t record = 256;
  constexpr std::uint32_t other = 512;
  constexpr std::uint32_t owner = 768;
  constexpr std::uint32_t owner_record = 832;
  constexpr std::uint32_t destination = 1024;

  memory.store<std::uint8_t>(record, 24, 4);
  memory.store<std::uint8_t>(record, 25, 9);
  memory.store<std::uint32_t>(record, 28, 77);
  memory.store<std::uint8_t>(other, 0, 4);
  memory.store<std::uint8_t>(other, 1, 9);
  assert(core::select_record_or_zero(memory, record, other) == 77u);
  memory.store<std::uint8_t>(other, 1, 8);
  assert(core::select_record_or_zero(memory, record, other) == 0u);

  memory.store<std::uint8_t>(record, 628, 1);
  memory.store<std::uint8_t>(record, 629, 2);
  memory.store<std::uint8_t>(record, 632, 3);
  memory.store<std::uint8_t>(record, 1801, 4);
  assert(core::read_byte_628(memory, record) == 1u);
  assert(core::read_byte_629(memory, record) == 2u);
  assert(core::read_byte_632(memory, record) == 3u);
  assert(core::read_byte_1801(memory, record) == 4u);

  memory.store<std::uint32_t>(record, 0, 0x11223344u);
  memory.store<std::uint32_t>(record, 4, 0x55667788u);
  core::copy_two_words(memory, destination, 0xffffffffu, record);
  assert(memory.load<std::uint32_t>(destination) == 0x11223344u);
  assert(memory.load<std::uint32_t>(destination, 4) == 0x55667788u);
  core::copy_u16(memory, destination, 0, record);
  assert(memory.load<std::uint16_t>(destination) == 0x3344u);
  core::copy_u32(memory, 0, destination, record);
  assert(memory.load<std::uint32_t>(destination) == 0x11223344u);

  memory.store<std::uint32_t>(owner, 0, owner_record);
  memory.store<std::uint32_t>(owner_record, 0, record);
  memory.store<std::uint32_t>(owner_record, 4, record + 8);
  memory.store<std::uint32_t>(record, 4, 0xaabbccddu);
  memory.store<std::uint32_t>(record, 8, 0x01020304u);
  memory.store<std::uint32_t>(record + 8, 0, 0xaabbccddu);
  memory.store<std::uint32_t>(record + 8, 4, 0x01020304u);
  memory.store<std::uint8_t>(record, 12, 0);
  core::copy_selected_word_pair(memory, destination, owner, record);
  assert(memory.load<std::uint32_t>(destination) == 0x11223344u);
  memory.store<std::uint8_t>(record, 12, 1);
  core::copy_selected_word_pair_plus_4(memory, destination, owner, record);
  assert(memory.load<std::uint32_t>(destination) == 0xaabbccddu);
}

void legacy_nested_and_animation_helpers_preserve_layout() {
  std::array<std::byte, 4096> bytes{};
  const core::LinearMemory memory(bytes);
  constexpr std::uint32_t base = 100;
  constexpr std::uint32_t first = 200;
  constexpr std::uint32_t second = 300;
  constexpr std::uint32_t pair = 400;
  memory.store<std::uint32_t>(base, 0, first);
  memory.store<std::uint32_t>(first, 0, second);
  memory.store<std::uint32_t>(second, 4, 91);
  memory.store<float>(second, 0, 3.5f);
  memory.store<std::uint32_t>(first, 8, pair);
  memory.store<std::uint32_t>(pair, 0, 0x11223344u);
  memory.store<std::uint32_t>(pair, 4, 0x55667788u);
  assert(core::read_nested_plus_4(memory, base, 0) == 91u);
  assert(core::read_nested_f32(memory, base, 0) == 3.5f);
  core::copy_nested_word_pair(memory, 512, base, 0);
  assert(memory.load<std::uint32_t>(512, 4) == 0x55667788u);

  memory.store<float>(600, 40, 12.0f);
  memory.store<std::uint8_t>(600, 44, 1);
  assert(core::read_f32_or_90(memory, 0, 600) == 12.0f);
  memory.store<std::uint8_t>(600, 44, 0);
  assert(core::read_f32_or_90(memory, 0, 600) == 90.0f);
}

void compatibility_accessors_read_only_the_required_fields() {
  {
    std::array<std::byte, 629> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint8_t>(0, 628, 73);
    assert(core::read_byte_628(memory, 0) == 73u);
  }
  {
    std::array<std::byte, 630> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint8_t>(0, 629, 74);
    assert(core::read_byte_629(memory, 0) == 74u);
  }
  {
    std::array<std::byte, 633> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint8_t>(0, 632, 75);
    assert(core::read_byte_632(memory, 0) == 75u);
  }
  {
    std::array<std::byte, 16> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint32_t>(0, 0, 4);
    memory.store<std::uint32_t>(4, 0, 8);
    memory.store<std::uint32_t>(8, 4, 91);
    assert(core::read_nested_plus_4(memory, 0, 0) == 91u);
  }
  {
    std::array<std::byte, 12> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint32_t>(0, 0, 4);
    memory.store<std::uint32_t>(4, 0, 8);
    memory.store<float>(8, 0, 3.5f);
    assert(core::read_nested_f32(memory, 0, 0) == 3.5f);
  }
  {
    std::array<std::byte, 32> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint32_t>(0, 0, 4);
    memory.store<std::uint32_t>(4, 0, 0xffffffffu);
    memory.store<std::uint32_t>(4, 8, 16);
    memory.store<std::uint64_t>(16, 0, 0x1234567811223344ull);
    core::copy_nested_word_pair(memory, 24, 0, 0);
    assert(memory.load<std::uint64_t>(24) == 0x1234567811223344ull);
  }
}

void unselected_payloads_are_not_dereferenced() {
  {
    std::array<std::byte, 3> bytes{std::byte{1}, std::byte{2}, std::byte{3}};
    const core::LinearMemory memory(bytes);
    assert(core::equal_two_bytes(memory, 0, 0, 1) == 0u);
  }
  {
    std::array<std::byte, 32> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint8_t>(0, 24, 7);
    memory.store<std::uint8_t>(0, 25, 8);
    memory.store<std::uint8_t>(0, 0, 9);
    memory.store<std::uint8_t>(0, 1, 8);
    assert(core::select_record_or_zero(memory, 0, 0) == 0u);
  }
  {
    std::array<std::byte, 64> bytes{};
    const core::LinearMemory memory(bytes);
    memory.store<std::uint32_t>(0, 0, 4);
    memory.store<std::uint32_t>(4, 0, 0xffffffffu);
    memory.store<std::uint32_t>(4, 4, 0xffffffffu);
    memory.store<std::uint8_t>(16, 12, 1);
    memory.store<std::uint64_t>(16, 4, 0x1234567811223344ull);
    core::copy_selected_word_pair(memory, 48, 0, 16);
    assert(memory.load<std::uint64_t>(48) == 0x1234567811223344ull);
    core::copy_selected_word_pair_plus_4(memory, 48, 0, 16);
    assert(memory.load<std::uint64_t>(48) == 0x1234567811223344ull);
  }
}

void overlapping_copies_keep_eight_byte_chunk_order() {
  std::array<std::byte, 32> bytes{};
  const core::LinearMemory memory(bytes);
  memory.store<std::uint64_t>(0, 0, 0x1122334455667788ull);
  memory.store<std::uint64_t>(0, 8, 0x99aabbccddeeff00ull);
  core::copy_two_words(memory, 8, 0xffffffffu, 0);
  assert(memory.load<std::uint64_t>(8) == 0x1122334455667788ull);
  assert(memory.load<std::uint64_t>(16) == 0x1122334455667788ull);

  memory.store<std::uint64_t>(0, 0, 0x0102030405060708ull);
  memory.store<std::uint64_t>(0, 8, 0x1112131415161718ull);
  core::copy_two_words(memory, 4, 0xffffffffu, 0);
  assert(memory.load<std::uint64_t>(4) == 0x0102030405060708ull);
  assert(memory.load<std::uint64_t>(12) == 0x1112131401020304ull);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    std::array<std::byte, 32> bytes{};
    const core::LinearMemory memory(bytes);
    const std::string_view mode(argv[1]);
    if (mode == "u32-out-of-bounds") (void)core::load_u32(memory, 29);
    if (mode == "invalid-nested") (void)core::read_nested_f32(memory, 30, 0);
    if (mode == "offset-does-not-wrap") core::write_six_and_copy_pair(
        memory, 0xfffffff8u, 0, 0);
    if (mode == "pair-comparison-eager") {
      const core::LinearMemory short_memory(std::span(bytes).first(2));
      short_memory.store<std::uint8_t>(0, 0, 1);
      short_memory.store<std::uint8_t>(0, 1, 2);
      (void)core::equal_two_bytes(short_memory, 0, 0, 1);
    }
    if (mode == "key-selector-eager") {
      const core::LinearMemory short_memory(std::span(bytes).first(26));
      short_memory.store<std::uint8_t>(0, 24, 1);
      (void)core::select_record_or_zero(short_memory, 0, 0);
    }
    if (mode == "owner-pointer-eager") {
      memory.store<std::uint32_t>(0, 0, 0xffffffffu);
      memory.store<std::uint8_t>(4, 12, 1);
      core::copy_selected_word_pair(memory, 24, 0, 4);
    }
    return 1;
  }
  legacy_readers_and_writers_delegate_to_typed_helpers();
  legacy_field_and_selection_helpers_preserve_layout();
  legacy_nested_and_animation_helpers_preserve_layout();
  compatibility_accessors_read_only_the_required_fields();
  unselected_payloads_are_not_dereferenced();
  overlapping_copies_keep_eight_byte_chunk_order();
}

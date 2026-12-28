#include "host/storage_helpers_abi.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace core = florr::client::core;

namespace {

template <std::size_t Size>
std::array<std::byte, Size> pattern() {
  std::array<std::byte, Size> bytes;
  for (std::size_t index = 0; index < Size; ++index) {
    bytes[index] = static_cast<std::byte>((index * 13u + 7u) & 255u);
  }
  return bytes;
}

template <std::size_t Width, std::size_t Size>
void transfer(std::array<std::byte, Size>& bytes, std::size_t destination,
               std::size_t source) {
  std::array<std::byte, Width> value;
  std::copy_n(bytes.begin() + source, Width, value.begin());
  std::copy(value.begin(), value.end(), bytes.begin() + destination);
}

void initializers_and_trivial_fields_touch_only_their_fields() {
  auto bytes = pattern<4096>();
  const core::LinearMemory memory(bytes);
  const auto before = bytes;
  core::initialize_invalid_record(memory, 16, 1, 2, 3);
  core::initialize_invalid_record_with_payload(memory, 48, 1, -17, 2, 3);
  for (const auto address : {16u, 48u}) {
    assert(memory.load<std::uint64_t>(address) == 0);
    assert(memory.load<std::int64_t>(address, 8) == -1);
    assert(bytes[address - 1] == before[address - 1]);
    assert(bytes[address + 16] == before[address + 16]);
  }
  assert(core::return_first_argument(0xabcdef12u, 1, 2) == 0xabcdef12u);

  memory.store<std::uint32_t>(100, 0, 0x12345678u);
  assert(core::store_word_at_32_return_zero(memory, 999, 120, 100) == 0);
  assert(memory.load<std::uint32_t>(120, 32) == 0x12345678u);
  assert(core::read_first_byte(memory, 100) == 0x78u);
  assert(core::read_first_byte(memory, bytes.size() - 1) ==
         std::to_integer<std::uint8_t>(bytes.back()));
  assert(core::set_record_active(memory, 200, 999) == 0);
  assert(memory.load<std::uint32_t>(200, 96) == 1);
  memory.store<std::uint32_t>(200, 96, 500);
  memory.store<std::uint32_t>(500, 8, 0x89abcdefu);
  assert(core::read_nested_word_plus_8(memory, 200) == 0x89abcdefu);

  for (const auto address : {600u, 700u, 800u}) {
    if (address == 600) core::store_negative_thousand(memory, 999, address);
    if (address == 700) core::store_negative_992(memory, 999, address);
    if (address == 800) core::initialize_small_color_record(memory, address, 999);
  }
  assert(memory.load<std::int32_t>(600) == -1000);
  assert(memory.load<std::int32_t>(700) == -992);
  assert(memory.load<std::uint16_t>(800) == 14479);
  assert(memory.load<std::uint8_t>(800, 2) == 56);
  assert(bytes[803] == before[803]);

  memory.store<std::uint32_t>(900, 4, 0xaabbccddu);
  core::copy_word_to_40_with_negative_991(memory, 900, 1000);
  assert(memory.load<std::int32_t>(1000) == -991);
  assert(memory.load<std::uint32_t>(1000, 40) == 0xaabbccddu);
  assert(core::record_payload_plus_3352(100) == 3452);
  assert(core::record_payload_plus_3352(0xfffffff0u) == 3336u);
}

void clears_and_resets_preserve_unselected_fields() {
  auto bytes = pattern<8192>();
  const core::LinearMemory memory(bytes);
  auto expected = bytes;
  constexpr std::uint32_t record = 128;
  core::clear_six_words(memory, record);
  std::fill_n(expected.begin() + record + 8, 48, std::byte{});
  assert(bytes == expected);

  core::clear_three_words(memory, 256, 1, 2);
  std::fill_n(expected.begin() + 256, 24, std::byte{});
  assert(bytes == expected);
  core::clear_byte_edges_12(memory, 320, 1, 2);
  expected[320] = expected[332] = std::byte{};
  assert(bytes == expected);
  core::clear_byte_edges_8(memory, 352, 1, 2);
  expected[352] = expected[360] = std::byte{};
  assert(bytes == expected);
  core::clear_two_leading_bytes(memory, 384, 1, 2);
  expected[384] = expected[388] = std::byte{};
  assert(bytes == expected);
  core::clear_two_leading_bytes_alt(memory, 416, 1, 2);
  expected[416] = expected[420] = std::byte{};
  assert(bytes == expected);
  core::clear_byte_48(memory, 448);
  expected[496] = std::byte{};
  assert(bytes == expected);

  for (const auto value : {0u, 1u, 128u, 255u}) {
    memory.store<std::uint8_t>(1000, 372, value);
    memory.store<std::uint8_t>(1000, 1928, value);
    memory.store<std::uint32_t>(1000, 672, 4000);
    memory.store<std::uint8_t>(4000, 3328, value);
    const auto pre_reset = bytes;
    core::reset_byte_372(memory, 1000);
    core::reset_byte_1928(memory, 1000);
    core::reset_payload_byte_3328(memory, 1000);
    expected = pre_reset;
    expected[1372] = expected[2928] = expected[7328] = std::byte{};
    assert(bytes == expected);
  }

  memory.store<std::uint8_t>(1000, 1664, 0);
  memory.store<std::uint8_t>(1000, 976, 137);
  core::reset_bytes_1664_and_976(memory, 1000);
  assert(memory.load<std::uint8_t>(1000, 976) == 137);
  memory.store<std::uint8_t>(1000, 1664, 12);
  core::reset_bytes_1664_and_976(memory, 1000);
  assert(memory.load<std::uint8_t>(1000, 1664) == 0);
  assert(memory.load<std::uint8_t>(1000, 976) == 0);
}

void tail_selection_and_copy_preserve_boundaries_and_aliases() {
  std::array<std::byte, 1820> minimum_record{};
  const core::LinearMemory minimum_memory(minimum_record);
  assert(core::record_tail_is_kind_two(minimum_memory, 0) == 0);

  auto bytes = pattern<4096>();
  const core::LinearMemory memory(bytes);
  constexpr std::uint32_t record = 100;
  memory.store<std::uint32_t>(record, 1816, 3000);
  for (const auto kind : {0u, 1u, 2u, 255u}) {
    memory.store<std::uint8_t>(3000, 104, kind);
    assert(core::record_tail_is_kind_two(memory, record) == (kind == 2 ? 1u : 0u));
  }

  for (const auto delta : {-12, -4, 0, 4, 8, 12}) {
    bytes = pattern<4096>();
    auto expected = bytes;
    constexpr std::uint32_t source = 100;
    const auto destination =
        static_cast<std::uint32_t>(source + 1804 + delta);
    transfer<8>(expected, destination, source + 1804);
    transfer<4>(expected, destination + 8, source + 1812);
    core::copy_record_tail(memory, destination, source);
    assert(bytes == expected);
  }
}

void move_and_effect_copies_preserve_sequential_alias_order() {
  for (std::int32_t delta = -31; delta <= 31; ++delta) {
    auto bytes = pattern<160>();
    const core::LinearMemory memory(bytes);
    auto expected = bytes;
    constexpr std::uint32_t source = 64;
    const auto destination = static_cast<std::uint32_t>(source + delta);
    transfer<8>(expected, destination, source);
    transfer<8>(expected, destination + 5, source + 5);
    std::array<std::byte, 4> moved_value;
    std::copy_n(expected.begin() + source + 16, 4, moved_value.begin());
    std::fill_n(expected.begin() + source + 16, 4, std::byte{});
    std::copy(moved_value.begin(), moved_value.end(),
              expected.begin() + destination + 16);
    core::move_record_with_reset(memory, destination, source);
    assert(bytes == expected);

    bytes = pattern<160>();
    expected = bytes;
    for (const auto field : {0u, 22u, 16u, 8u}) {
      transfer<8>(expected, destination + field, source + field);
    }
    expected[destination + 30] = std::byte{1};
    core::copy_effect_record(memory, destination, source);
    assert(bytes == expected);
  }

  auto bytes = pattern<128>();
  const core::LinearMemory memory(bytes);
  core::copy_word_to_40_with_negative_991(memory, 28, 32);
  assert(memory.load<std::int32_t>(32) == -991);
  assert(memory.load<std::int32_t>(32, 40) == -991);
}

void exact_minimum_extents_are_sufficient() {
  std::array<std::byte, 16> invalid{};
  core::initialize_invalid_record(core::LinearMemory(invalid), 0, 1, 2, 3);
  std::array<std::byte, 3> color{};
  core::initialize_small_color_record(core::LinearMemory(color), 0, 1);
  assert(color[2] == std::byte{56});
  std::array<std::byte, 20> movable{};
  core::move_record_with_reset(core::LinearMemory(movable), 0, 0);
  std::array<std::byte, 31> effect{};
  core::copy_effect_record(core::LinearMemory(effect), 0, 0);
  assert(effect.back() == std::byte{1});
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) {
    const std::string_view mode(argv[1]);
    std::array<std::byte, 4096> bytes{};
    const core::LinearMemory memory(bytes);
    if (mode == "invalid-first-byte") {
      static_cast<void>(core::read_first_byte(memory, bytes.size()));
    }
    if (mode == "invalid-nested-pointer") {
      memory.store<std::uint32_t>(0, 96, 4090);
      static_cast<void>(core::read_nested_word_plus_8(memory, 0));
    }
    if (mode == "invalid-tail-pointer") {
      memory.store<std::uint32_t>(0, 1816, 4090);
      static_cast<void>(core::record_tail_is_kind_two(memory, 0));
    }
    if (mode == "invalid-payload") {
      memory.store<std::uint32_t>(0, 672, 1000);
      core::reset_payload_byte_3328(memory, 0);
    }
    if (mode == "invalid-move-destination") {
      core::move_record_with_reset(memory, 4080, 0);
    }
    if (mode == "invalid-effect-source") {
      core::copy_effect_record(memory, 0, 4080);
    }
    if (mode == "invalid-field-offset") {
      core::reset_byte_372(memory, 0xfffffff0u);
    }
    return 8;
  }
  initializers_and_trivial_fields_touch_only_their_fields();
  clears_and_resets_preserve_unselected_fields();
  tail_selection_and_copy_preserve_boundaries_and_aliases();
  move_and_effect_copies_preserve_sequential_alias_order();
  exact_minimum_extents_are_sufficient();
}

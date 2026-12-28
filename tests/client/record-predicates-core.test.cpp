#include "core/record_predicates.hpp"
#include "host/record_predicates_abi.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace core = florr::client::core;
namespace host = florr::client::host;
using core::LinearMemory;

namespace {

void typed_predicates_cover_values() {
  assert(core::record_ready_or_flag({0, 16}));
  assert(core::record_ready_or_flag({1, 0}));
  assert(!core::record_ready_or_flag({1, 16}));

  for (std::uint32_t value = 0; value < 65536; ++value) {
    const auto selected = core::select_byte_or_record(value);
    assert(selected.has_value() == ((value & 0x80u) == 0));
    if (selected) assert(*selected == static_cast<std::uint8_t>(value));
  }
  assert(!core::select_word_or_pointer({0x12345678u, false}));
  assert(core::select_word_or_pointer({0x12345678u, true}) == 0x12345678u);
  assert(core::select_word_or_pointer({0, true}).has_value());
  assert(core::nested_record_has_payload({true, 1}));
  assert(!core::nested_record_has_payload({true, 0}));
  assert(!core::nested_record_has_payload({false, 1}));

  const core::RecordFloatPosition left{5.0f, 3.0f};
  const core::RecordFloatPosition right{2.0f, 8.0f};
  assert(core::less_x(left, right));
  assert(!core::greater_x(left, right));
  assert(!core::less_y(left, right));
  assert(core::greater_y(left, right));
  assert(!core::less_x(left, left));
  assert(!core::greater_y(left, left));
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  assert(!core::less_x({nan, 0}, right));
  assert(!core::greater_x(left, {nan, 0}));
  assert(!core::less_y({0, nan}, right));
  assert(!core::greater_y(left, {0, nan}));

  const auto difference = core::subtract_position({1.0, 4.0}, {8.0, 10.0});
  assert(difference.x == 7.0 && difference.y == 6.0);
  assert(core::record_matches_pair({{4, 5}, false}, {4, 5}));
  assert(!core::record_matches_pair({{4, 5}, true}, {4, 5}));
  assert(!core::record_matches_pair({{4, 5}, false}, {4, 6}));
  const core::RecordFieldKey key{0x1234, 55, 99};
  assert(core::record_fields_equal(key, key));
  assert(!core::record_fields_differ(key, key));
  for (const auto other : std::array<core::RecordFieldKey, 3>{
           {{0x1235, 55, 99}, {0x1234, 56, 99}, {0x1234, 55, 100}}}) {
    assert(core::record_fields_differ(key, other));
    assert(!core::record_fields_equal(key, other));
  }
  assert(core::animation_bucket(9));
  assert(!core::animation_bucket(10));
}

void typed_sequences_use_bounded_standard_algorithms() {
  const std::array<std::byte, 4> source{
      std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
  std::array<std::byte, 6> destination{};
  assert(core::copy_byte_range(source, destination));
  assert(std::equal(source.begin(), source.end(), destination.begin()));
  assert(destination[4] == std::byte{} && destination[5] == std::byte{});
  const auto before = destination;
  assert(!core::copy_byte_range(source,
                                std::span<std::byte>(destination).first(3)));
  assert(destination == before);
  assert(core::copy_byte_range({}, {}));

  const std::array<std::int8_t, 5> signed_bytes{-128, -3, 0, 1, 127};
  std::array<std::int32_t, 6> widened{};
  assert(core::widen_signed_byte_range(signed_bytes, widened));
  assert((widened ==
          std::array<std::int32_t, 6>{-128, -3, 0, 1, 127, 0}));
  const auto before_widen = widened;
  assert(!core::widen_signed_byte_range(
      signed_bytes, std::span<std::int32_t>(widened).first(4)));
  assert(widened == before_widen);
  assert(core::widen_signed_byte_range({}, {}));
}

void time_scales_cover_all_byte_inputs() {
  constexpr std::array<float, 10> expected{
      960000.0f, 480000.0f, 240000.0f, 120000.0f, 60000.0f,
      30000.0f,  10000.0f,  4000.0f,   2000.0f,  2000.0f};
  std::array<std::byte, 128> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t record = 8;
  for (std::uint32_t value = 0; value < 256; ++value) {
    const auto byte = static_cast<std::uint8_t>(value);
    const auto animation = value < expected.size() ? expected[value] : 0.0f;
    const auto selected = value < 8 ? 8u : value;
    const auto rarity = static_cast<float>(((9u - selected) & 255u) * 1000u);
    assert(core::animation_time_scale(byte) == animation);
    assert(core::rarity_time_scale(byte) == rarity);
    memory.store<std::uint8_t>(record, 5, byte);
    assert(host::animation_time_scale(memory, record) == animation);
    assert(host::rarity_time_scale(memory, record) == rarity);
  }
}

void host_scalar_and_selection_adapters() {
  std::array<std::byte, 8192> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t record = 100;
  constexpr std::uint32_t primary = 300;
  constexpr std::uint32_t secondary = 400;
  memory.store<std::uint32_t>(record, 64, primary);
  memory.store<std::uint32_t>(record, 96, secondary);
  memory.store<std::uint8_t>(primary, 12, 1);
  memory.store<std::uint8_t>(secondary, 12, 16);
  assert(host::record_ready_or_flag(memory, 0, record) == 0);
  memory.store<std::uint8_t>(secondary, 12, 0);
  assert(host::record_ready_or_flag(memory, 0, record) == 1);

  memory.store<std::int8_t>(record, 8, -128);
  memory.store<std::int8_t>(record, 9, -7);
  assert(host::read_signed_byte_at_9(memory, record) == -7);
  assert(host::read_signed_byte_at_8(memory, record) == -128);
  memory.store<std::uint32_t>(record, 12, 0x11223344u);
  memory.store<std::uint32_t>(record, 8, 0xaabbccddu);
  assert(host::read_word_at_12(memory, record) == 0x11223344u);
  assert(host::read_word_at_8(memory, record) == 0xaabbccddu);
  memory.store<std::uint8_t>(record, 1, 77);
  assert(host::read_second_byte(memory, 0, record) == 77);
  memory.store<std::uint8_t>(record, 2096, 91);
  assert(host::read_byte_2096(memory, record) == 91);

  memory.store<std::uint32_t>(record, 0, 0x12345678u);
  memory.store<std::uint8_t>(record, 11, 0x80u);
  assert(host::select_word_or_pointer(memory, record) == 0x12345678u);
  memory.store<std::uint8_t>(record, 11, 0);
  assert(host::select_word_or_pointer(memory, record) == record);
  assert(host::select_byte_or_record(memory, record, 0x7fu) == 0x7fu);
  assert(host::select_byte_or_record(memory, record, 0x80u) == record);
  assert(host::select_byte_or_record(memory, record, 0x12345601u) == 1);
  memory.store<std::uint8_t>(record, 104, 9);
  assert(host::animation_bucket(memory, record) == 1);
  memory.store<std::uint8_t>(record, 104, 10);
  assert(host::animation_bucket(memory, record) == 0);
}

void host_nested_payload_adapters() {
  std::array<std::byte, 8192> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t slot = 100;
  constexpr std::uint32_t record = slot + 25347;
  constexpr std::uint32_t nested = 300;
  constexpr std::uint32_t payload = 2000;
  memory.store<std::uint32_t>(slot, 0, nested);
  memory.store<std::uint32_t>(nested, 1096, 1);
  memory.store<std::uint32_t>(nested, 1104, payload);
  memory.store<std::uint32_t>(payload, 0, 1);
  assert(host::nested_record_has_payload(memory, record) == 1);
  memory.store<std::uint32_t>(payload, 0, 0);
  assert(host::nested_record_has_payload(memory, record) == 0);
  memory.store<std::uint32_t>(nested, 1096, 0);
  memory.store<std::uint32_t>(nested, 1104, 0xffffffffu);
  assert(host::nested_record_has_payload(memory, record) == 0);

  // The biased owner lookup subtracts in wasm32 before reading the pointer.
  std::array<std::byte, 1120> small{};
  LinearMemory small_memory(small);
  small_memory.store<std::uint32_t>(0, 0, 0);
  assert(host::nested_record_has_payload(small_memory, 25347) == 0);
}

void host_copy_adapters_preserve_forward_overlap() {
  std::array<std::byte, 128> bytes{};
  LinearMemory memory(bytes);
  for (std::uint32_t index = 0; index < 4; ++index) {
    memory.store<std::uint8_t>(20 + index, 0,
                               static_cast<std::uint8_t>(index + 1));
  }
  assert(host::copy_byte_range(memory, 0, 20, 24, 21) == 24);
  for (std::uint32_t index = 0; index < 5; ++index) {
    assert(memory.load<std::uint8_t>(20 + index) == 1);
  }
  for (std::uint32_t index = 0; index < 4; ++index) {
    memory.store<std::uint8_t>(30 + index, 0,
                               static_cast<std::uint8_t>(index + 1));
  }
  assert(host::copy_byte_range(memory, 0, 30, 34, 29) == 34);
  for (std::uint32_t index = 0; index < 4; ++index) {
    assert(memory.load<std::uint8_t>(29 + index) == index + 1);
  }
  assert(host::copy_byte_range(memory, 0, 0xffffffffu, 0xffffffffu,
                               0xffffffffu) == 0xffffffffu);

  memory.store<std::int8_t>(40, 0, -2);
  memory.store<std::int8_t>(41, 0, 127);
  assert(host::widen_signed_byte_range(memory, 0, 40, 42, 60) == 42);
  assert(memory.load<std::int32_t>(60) == -2);
  assert(memory.load<std::int32_t>(64) == 127);
  memory.store<std::int8_t>(80, 0, -2);
  memory.store<std::int8_t>(81, 0, 1);
  assert(host::widen_signed_byte_range(memory, 0, 80, 82, 80) == 82);
  assert(memory.load<std::int32_t>(80) == -2);
  assert(memory.load<std::int32_t>(84) == -1);
  assert(host::widen_signed_byte_range(memory, 0, 0xffffffffu, 0xffffffffu,
                                       0xffffffffu) == 0xffffffffu);
}

void host_comparison_and_position_adapters() {
  std::array<std::byte, 1024> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t left = 100;
  constexpr std::uint32_t right = 200;
  memory.store<float>(left, 8, 5.0f);
  memory.store<float>(right, 8, 2.0f);
  memory.store<float>(left, 12, 3.0f);
  memory.store<float>(right, 12, 8.0f);
  assert(host::less_x(memory, left, right) == 1);
  assert(host::greater_x(memory, left, right) == 0);
  assert(host::less_y(memory, left, right) == 0);
  assert(host::greater_y(memory, left, right) == 1);

  constexpr std::uint32_t pair_record = 300;
  constexpr std::uint32_t pair = 400;
  memory.store<std::uint8_t>(pair_record, 24, 4);
  memory.store<std::uint8_t>(pair_record, 25, 5);
  memory.store<std::uint8_t>(pair_record, 27, 0);
  memory.store<std::uint8_t>(pair, 0, 4);
  memory.store<std::uint8_t>(pair, 1, 5);
  assert(host::record_matches_pair(memory, pair_record, pair) == 1);
  memory.store<std::uint8_t>(pair, 1, 6);
  assert(host::record_matches_pair(memory, pair_record, pair) == 0);

  constexpr std::uint32_t fields_left = 500;
  constexpr std::uint32_t fields_right = 600;
  for (const auto at : {fields_left, fields_right}) {
    memory.store<std::uint16_t>(at, 0, 0x1234u);
    memory.store<std::uint32_t>(at, 4, 55);
    memory.store<std::uint32_t>(at, 16, 99);
  }
  assert(host::record_fields_equal(memory, 0, fields_left, fields_right) == 1);
  assert(host::record_fields_differ(memory, 0, fields_left, fields_right) == 0);
  memory.store<std::uint32_t>(fields_right, 16, 100);
  assert(host::record_fields_equal(memory, 0, fields_left, fields_right) == 0);
  assert(host::record_fields_differ(memory, 0, fields_left, fields_right) == 1);

  constexpr std::uint32_t source = 700;
  constexpr std::uint32_t destination = 800;
  memory.store<double>(source, 0, 1.0);
  memory.store<double>(source, 8, 4.0);
  memory.store<double>(source, 16, 8.0);
  memory.store<double>(source, 24, 10.0);
  host::subtract_position(memory, destination, source, 999.0);
  assert(memory.load<double>(destination) == 7.0);
  assert(memory.load<double>(destination, 8) == 6.0);
  host::subtract_position(memory, source + 8, source, 0.0);
  assert(memory.load<double>(source, 8) == 7.0);
  assert(memory.load<double>(source, 16) == 3.0);
}

void host_reads_only_fields_required_by_the_abi_branch() {
  std::array<std::byte, 68> readiness_bytes{};
  LinearMemory readiness(readiness_bytes);
  readiness.store<std::uint32_t>(0, 64, 0);
  assert(host::record_ready_or_flag(readiness, 0, 0) == 1);

  std::array<std::byte, 28> pair_bytes{};
  LinearMemory pair_memory(pair_bytes);
  pair_memory.store<std::uint8_t>(0, 27, 1);
  assert(host::record_matches_pair(pair_memory, 0, 0xffffffffu) == 0);

  std::array<std::byte, 12> x_bytes{};
  LinearMemory x_memory(x_bytes);
  x_memory.store<float>(0, 8, 1.0f);
  assert(host::less_x(x_memory, 0, 0) == 0);
  assert(host::greater_x(x_memory, 0, 0) == 0);
}

int run_trap_mode(std::string_view mode) {
  if (mode == "pair-second-byte") {
    std::array<std::byte, 64> bytes{};
    LinearMemory memory(bytes);
    memory.store<std::uint8_t>(0, 24, 1);
    memory.store<std::uint8_t>(63, 0, 2);
    return static_cast<int>(host::record_matches_pair(memory, 0, 63));
  }
  if (mode == "fields-equal-eager" || mode == "fields-differ-eager") {
    std::array<std::byte, 32> bytes{};
    LinearMemory memory(bytes);
    memory.store<std::uint16_t>(0, 0, 1);
    memory.store<std::uint16_t>(30, 0, 2);
    return mode == "fields-equal-eager"
               ? static_cast<int>(host::record_fields_equal(memory, 0, 0, 30))
               : static_cast<int>(host::record_fields_differ(memory, 0, 0, 30));
  }
  if (mode == "copy-out-of-bounds" || mode == "widen-out-of-bounds") {
    std::array<std::byte, 16> bytes{};
    LinearMemory memory(bytes);
    return mode == "copy-out-of-bounds"
               ? static_cast<int>(host::copy_byte_range(memory, 0, 0, 2, 15))
               : static_cast<int>(
                     host::widen_signed_byte_range(memory, 0, 0, 1, 15));
  }
  if (mode == "getter-offset-overflow") {
    std::array<std::byte, 32> bytes{};
    LinearMemory memory(bytes);
    return static_cast<int>(host::read_word_at_12(memory, 0xfffffffcu));
  }
  assert(false && "Unknown trap mode");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) return run_trap_mode(argv[1]);
  typed_predicates_cover_values();
  typed_sequences_use_bounded_standard_algorithms();
  time_scales_cover_all_byte_inputs();
  host_scalar_and_selection_adapters();
  host_nested_payload_adapters();
  host_copy_adapters_preserve_forward_overlap();
  host_comparison_and_position_adapters();
  host_reads_only_fields_required_by_the_abi_branch();
}

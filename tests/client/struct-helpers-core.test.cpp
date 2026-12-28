#include "core/struct_helpers.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace core = florr::client::core;

namespace {

void little_endian_readers_are_bounded_and_typed() {
  const std::array<std::byte, 4> bytes{
      std::byte{0x78}, std::byte{0x56}, std::byte{0x34}, std::byte{0x12}};
  assert(core::read_u16_le(std::span<const std::byte>(bytes).subspan(0, 2)) ==
         0x5678u);
  assert(core::read_u24_le(std::span<const std::byte>(bytes).subspan(0, 3)) ==
         0x345678u);
  assert(core::read_u32_le(bytes) == 0x12345678u);

  const std::array<std::uint8_t, 4> octets{0x78, 0x56, 0x34, 0x12};
  assert(core::read_u16_le(std::span<const std::uint8_t>(octets).subspan(0, 2)) ==
         0x5678u);
  assert(core::read_u24_le(std::span<const std::uint8_t>(octets).subspan(0, 3)) ==
         0x345678u);
  assert(core::read_u32_le(octets) == 0x12345678u);
}

void typed_records_cover_selection_and_constants() {
  const core::WordPair pair{0x11223344u, 0x55667788u};
  assert(core::copy_word_pair(pair).low == pair.low);
  assert(core::copy_word_pair(pair).high == pair.high);
  assert(core::tagged_six(pair).tag == 6u);
  assert(core::tagged_six(pair).words.high == pair.high);

  const auto stored = core::store_argument(0xdeadbeefu);
  assert(stored.value == 0xdeadbeefu && stored.status == 3u);
  const auto eleven = core::tagged_eleven();
  assert(eleven.value == 11.0f && eleven.present);

  assert(core::equal_word(7, 7));
  assert(core::unequal_word(7, 8));
  assert(core::greater_than_point_9999(1.0f));
  assert(!core::greater_than_point_9999(0.9999f));
  assert(core::equal_bytes({1, 2}, {1, 2}));
  assert(!core::equal_bytes({1, 2}, {1, 3}));
  assert(core::clear_edges({9, 8}).first == 0);
  assert(core::clear_edges({9, 8}).last == 0);
  assert(core::copy_u16(0x1234u) == 0x1234u);
  assert(core::copy_u32(0x12345678u) == 0x12345678u);
  assert(core::constant_minus_two() == -2);
  assert(core::equal_first_bytes(4, 4));
  assert(!core::equal_first_bytes(4, 5));
  assert(!core::greater_than_point_9999(std::numeric_limits<float>::quiet_NaN()));
  assert(core::greater_than_point_9999(std::numeric_limits<float>::infinity()));
}

void typed_records_cover_indexed_and_conditional_values() {
  const std::array<core::IndexedValueRecord, 2> records{{
      {{0, 1}, {2, 3}}, {{4, 5}, {6, 7}},
  }};
  assert(&core::indexed_record_value(records, 0) == &records[0].value);
  assert(core::indexed_record_value(records, 1).low == 6u);

  const core::PairMatchRecord record{{4, 9}, 77};
  assert(core::select_record_or_zero(record, {4, 9}) == 77u);
  assert(core::select_record_or_zero(record, {4, 8}) == 0u);

  assert(core::select_float({12.5f, true}) == 12.5f);
  assert(core::select_float({12.5f, false}) == 90.0f);
  assert(core::read_f32_or_90({4.0f, false}) == 90.0f);

  const core::ConditionalWordPair conditional{true, {1, 2}, {3, 4}};
  assert(core::select_conditional_pair(conditional).low == 3u);
  assert(core::copy_record_word_pair(conditional).high == 4u);
  const core::OwnerWordPairSelection owner{false, {1, 2}, {3, 4}};
  assert(core::select_owner_pair(owner).low == 3u);
  assert(core::copy_selected_word_pair_plus_4(owner).high == 4u);
  assert(core::copy_selected_word_pair(owner).low == 3u);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    const std::string_view mode(argv[1]);
    const std::array<std::byte, 1> short_input{};
    if (mode == "short-u16") (void)core::read_u16_le(short_input);
    if (mode == "short-u24") (void)core::read_u24_le(short_input);
    if (mode == "short-u32") (void)core::read_u32_le(short_input);
    if (mode == "invalid-index") {
      const std::array<core::IndexedValueRecord, 1> records{};
      (void)core::indexed_record_value(records, 1);
    }
    return 1;
  }
  little_endian_readers_are_bounded_and_typed();
  typed_records_cover_selection_and_constants();
  typed_records_cover_indexed_and_conditional_values();
}

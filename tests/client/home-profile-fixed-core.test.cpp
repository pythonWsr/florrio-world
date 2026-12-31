#include "net/home_profile.hpp"
#include "net/packet_reader.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

using florr::client::net::HomeProfileFixedFields;
using florr::client::net::PacketReader;
using florr::client::net::read_home_profile_fixed_fields;

namespace {

constexpr std::array<std::uint8_t, 12> header{
    12, 'h', 0, 'p', 0, 'n', 0, 2, 0x81, 1, 0x8f, 1};
constexpr std::array<std::uint8_t, 5> extension{7, 2, 0x34, 0x12, 1};
constexpr std::array<std::uint32_t, 9> counter_boundaries{
    0, 1, 127, 128, 16383, 16384, 2097152, 268435456,
    std::numeric_limits<std::uint32_t>::max()};

struct Observation {
  std::optional<HomeProfileFixedFields> fields;
  std::uint32_t cursor;
  std::uint32_t bit_cursor;
  std::size_t remaining;
  bool failed;
};

Observation observe(std::span<const std::uint8_t> input,
                    std::uint32_t cursor = 0,
                    std::uint32_t bit_cursor = 0) {
  PacketReader reader(std::as_bytes(input), cursor, bit_cursor);
  auto fields = read_home_profile_fixed_fields(reader);
  return {std::move(fields), reader.cursor(), reader.bit_cursor(),
          reader.remaining(), reader.failed()};
}

void append_unsigned(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
  do {
    const auto byte = static_cast<std::uint8_t>(value & 127);
    value >>= 7;
    bytes.push_back(static_cast<std::uint8_t>(byte | (value ? 128 : 0)));
  } while (value);
}

void append_signed(std::vector<std::uint8_t>& bytes, std::int64_t value) {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  append_unsigned(bytes, (bits << 1) ^ (std::uint64_t{0} - (bits >> 63)));
}

HomeProfileFixedFields pattern() {
  HomeProfileFixedFields result;
  for (std::size_t index = 0; index < result.inventory_counters.size(); ++index) {
    result.inventory_counters[index] =
        counter_boundaries[index % counter_boundaries.size()];
  }
  for (std::size_t index = 0; index < result.progress_bytes.size(); ++index) {
    result.progress_bytes[index] = static_cast<std::uint8_t>(index * 73 + 19);
  }
  return result;
}

std::vector<std::uint8_t> inventory_bytes(const HomeProfileFixedFields& fields) {
  std::vector<std::uint8_t> bytes(header.begin(), header.end());
  for (const auto counter : fields.inventory_counters) {
    append_unsigned(bytes, counter);
  }
  return bytes;
}

std::vector<std::uint8_t> fixed_bytes(const HomeProfileFixedFields& fields,
                                    std::uint8_t flag_padding = 0,
                                    std::uint32_t discarded = 0) {
  auto bytes = inventory_bytes(fields);
  bytes.insert(bytes.end(), fields.progress_bytes.begin(),
               fields.progress_bytes.end());
  auto flags = flag_padding;
  for (std::size_t bit = 0; bit < fields.packed_flags.size(); ++bit) {
    flags |= static_cast<std::uint8_t>(fields.packed_flags[bit]) << bit;
  }
  bytes.push_back(flags);
  append_signed(bytes, fields.signed_counter_after_progress);
  append_unsigned(bytes, discarded);
  return bytes;
}

void assert_values(const HomeProfileFixedFields& actual,
                   const HomeProfileFixedFields& expected) {
  assert(actual.header.public_handle == "h");
  assert(actual.header.support_pin == "p");
  assert(actual.header.nickname == "n");
  assert(!actual.header.ban_until);
  assert(actual.header.flag_after_ban);
  assert(actual.header.first_signed_counter == -65);
  assert(actual.header.experience == -72);
  assert(actual.inventory_counters == expected.inventory_counters);
  assert(actual.progress_bytes == expected.progress_bytes);
  assert(actual.packed_flags == expected.packed_flags);
  assert(actual.signed_counter_after_progress ==
         expected.signed_counter_after_progress);
}

void every_fixed_field_is_owned_and_the_extension_remains_unread() {
  auto expected = pattern();
  expected.packed_flags = {true, false, true, true};
  expected.signed_counter_after_progress =
      std::numeric_limits<std::int64_t>::min();
  auto bytes = fixed_bytes(expected, 0xf0,
                           std::numeric_limits<std::uint32_t>::max());
  const auto boundary = bytes.size();
  bytes.insert(bytes.end(), extension.begin(), extension.end());
  PacketReader reader(std::as_bytes(std::span(bytes)));
  const auto fields = read_home_profile_fixed_fields(reader);
  assert(fields);
  assert_values(*fields, expected);
  assert(reader.cursor() == boundary);
  assert(reader.bit_cursor() == 0);
  assert(reader.remaining() == extension.size());
  assert(!reader.failed());
  assert(reader.read_sparse_delta() == 6);
  assert(reader.read_varuint32() == 2);
  assert(reader.read_fixed_u16() == 0x1234);
  assert(reader.read_sparse_delta() == 0);
  assert(reader.remaining() == 0);
  assert(!reader.failed());
  bytes.assign(bytes.size(), 0);
  assert_values(*fields, expected);
}

void packed_flags_signed_limits_and_discarded_integer_are_independent() {
  constexpr std::array<std::int64_t, 7> counters{
      std::numeric_limits<std::int64_t>::min(), -65, -1, 0, 1, 64,
      std::numeric_limits<std::int64_t>::max()};
  constexpr std::array<std::uint32_t, 5> discarded{
      0, 127, 128, 16384, std::numeric_limits<std::uint32_t>::max()};
  for (std::uint8_t flags = 0; flags < 16; ++flags) {
    for (const auto counter : counters) {
      for (const auto ignored : discarded) {
        auto expected = pattern();
        for (std::size_t bit = 0; bit < expected.packed_flags.size(); ++bit) {
          expected.packed_flags[bit] = (flags >> bit) & 1;
        }
        expected.signed_counter_after_progress = counter;
        const auto bytes = fixed_bytes(expected, 0xf0, ignored);
        const auto result = observe(bytes);
        assert(result.fields);
        assert_values(*result.fields, expected);
        assert(result.fields->overrides_nickname_level_threshold() ==
               (expected.packed_flags[1] || expected.packed_flags[2]));
        assert(result.fields->discord_linked() == expected.packed_flags[1]);
        assert(result.fields->apple_linked() == expected.packed_flags[2]);
        assert(result.fields->passkey_linked() == expected.packed_flags[3]);
        assert(result.fields->suppresses_passkey_prompt() ==
               expected.packed_flags[3]);
        assert(result.cursor == bytes.size());
        assert(result.bit_cursor == 0);
        assert(result.remaining == 0);
        assert(!result.failed);
      }
    }
  }
}

void every_truncated_inventory_boundary_keeps_incremental_values() {
  auto expected = pattern();
  auto bytes = std::vector<std::uint8_t>(header.begin(), header.end());
  for (std::size_t index = 0; index < expected.inventory_counters.size(); ++index) {
    const auto value = expected.inventory_counters[index];
    std::vector<std::uint8_t> encoded;
    append_unsigned(encoded, value);
    for (std::size_t count = 0; count < encoded.size(); ++count) {
      auto truncated = bytes;
      truncated.insert(truncated.end(), encoded.begin(), encoded.begin() + count);
      const auto result = observe(truncated);
      assert(result.fields);
      assert(result.cursor == truncated.size());
      assert(result.bit_cursor == 0);
      assert(result.remaining == 0);
      assert(result.failed);
      for (std::size_t earlier = 0; earlier < index; ++earlier) {
        assert(result.fields->inventory_counters[earlier] ==
               expected.inventory_counters[earlier]);
      }
      std::uint32_t partial = 0;
      for (std::size_t group = 0; group < count; ++group) {
        partial |= static_cast<std::uint32_t>(encoded[group] & 127) <<
                   (group * 7);
      }
      assert(result.fields->inventory_counters[index] == partial);
      for (std::size_t later = index + 1;
           later < expected.inventory_counters.size(); ++later) {
        assert(result.fields->inventory_counters[later] == 0);
      }
      assert(std::ranges::all_of(result.fields->progress_bytes,
                                [](auto byte) { return byte == 0; }));
      assert(std::ranges::none_of(result.fields->packed_flags,
                                 [](auto flag) { return flag; }));
      assert(result.fields->signed_counter_after_progress == 0);
    }
    bytes.insert(bytes.end(), encoded.begin(), encoded.end());
  }
}

void every_progress_byte_and_later_integer_truncation_is_preserved() {
  auto expected = pattern();
  const auto inventory = inventory_bytes(expected);
  for (std::size_t count = 0; count <= expected.progress_bytes.size(); ++count) {
    auto bytes = inventory;
    bytes.insert(bytes.end(), expected.progress_bytes.begin(),
                 expected.progress_bytes.begin() + count);
    const auto result = observe(bytes);
    assert(result.fields);
    assert(result.fields->inventory_counters == expected.inventory_counters);
    for (std::size_t index = 0; index < expected.progress_bytes.size(); ++index) {
      assert(result.fields->progress_bytes[index] ==
             (index < count ? expected.progress_bytes[index] : 0));
    }
    assert(std::ranges::none_of(result.fields->packed_flags,
                               [](auto flag) { return flag; }));
    assert(result.fields->signed_counter_after_progress == 0);
    assert(result.cursor == bytes.size());
    assert(result.bit_cursor == 0);
    assert(result.failed);
  }

  expected.packed_flags = {true, true, true, true};
  auto before_signed = inventory;
  before_signed.insert(before_signed.end(), expected.progress_bytes.begin(),
                       expected.progress_bytes.end());
  before_signed.push_back(0xff);
  std::vector<std::uint8_t> encoded;
  append_signed(encoded, std::numeric_limits<std::int64_t>::min());
  for (std::size_t count = 0; count <= encoded.size(); ++count) {
    auto bytes = before_signed;
    bytes.insert(bytes.end(), encoded.begin(), encoded.begin() + count);
    const auto result = observe(bytes);
    assert(result.fields);
    auto partial_expected = expected;
    partial_expected.signed_counter_after_progress =
        count == encoded.size() ? std::numeric_limits<std::int64_t>::min()
        : count ? -(std::int64_t{1} << (count * 7 - 1)) : 0;
    assert_values(*result.fields, partial_expected);
    assert(result.cursor == bytes.size());
    assert(result.bit_cursor == 0);
    assert(result.failed);
  }

  auto before_discarded = before_signed;
  append_signed(before_discarded, -65);
  encoded.clear();
  append_unsigned(encoded, std::numeric_limits<std::uint32_t>::max());
  for (std::size_t count = 0; count <= encoded.size(); ++count) {
    auto bytes = before_discarded;
    bytes.insert(bytes.end(), encoded.begin(), encoded.begin() + count);
    const auto result = observe(bytes);
    assert(result.fields);
    auto partial_expected = expected;
    partial_expected.signed_counter_after_progress = -65;
    assert_values(*result.fields, partial_expected);
    assert(result.cursor == bytes.size());
    assert(result.bit_cursor == 0);
    assert(result.failed == (count != encoded.size()));
  }
}

void malformed_u32_diagnostics_do_not_reject_or_overread_the_fixed_fields() {
  HomeProfileFixedFields expected;
  auto bytes = fixed_bytes(expected);
  bytes.pop_back();
  bytes.insert(bytes.end(), {0x80, 0x80, 0x80, 0x80, 0xff});
  const auto boundary = bytes.size();
  bytes.insert(bytes.end(), extension.begin(), extension.end());
  const auto result = observe(bytes);
  assert(result.fields);
  assert_values(*result.fields, expected);
  assert(result.cursor == boundary);
  assert(result.bit_cursor == 0);
  assert(result.remaining == extension.size());
  assert(result.failed);

  bytes = fixed_bytes(expected);
  bytes.erase(bytes.begin() + header.size());
  bytes.insert(bytes.begin() + header.size(), {0x80, 0x80, 0x80, 0x80, 0xff});
  expected.inventory_counters.front() = 0xf0000000;
  const auto inventory_result = observe(bytes);
  assert(inventory_result.fields);
  assert_values(*inventory_result.fields, expected);
  assert(inventory_result.cursor == bytes.size());
  assert(inventory_result.failed);
}

void acceptance_alignment_and_replacement_match_the_header_boundary() {
  auto expected = pattern();
  auto bytes = fixed_bytes(expected);
  bytes.insert(bytes.begin(), 0xa5);
  for (std::uint32_t bit = 1; bit < 8; ++bit) {
    const auto result = observe(bytes, 0, bit);
    assert(result.fields);
    assert_values(*result.fields, expected);
    assert(result.cursor == bytes.size());
    assert(result.bit_cursor == 0);
    assert(!result.failed);
  }
  auto current = observe(bytes, 1).fields;
  assert(current);
  const std::array<std::uint8_t, 2> invalid{11, 0};
  const auto rejected = observe(invalid);
  assert(!rejected.fields);
  assert(rejected.cursor == 1);
  assert(rejected.remaining == 1);
  assert(!rejected.failed);
  current = rejected.fields;
  assert(!current);
  const auto partial = observe(header);
  current = partial.fields;
  assert(current);
  assert_values(*current, HomeProfileFixedFields{});
  assert(partial.cursor == header.size());
  assert(partial.failed);
  const std::array<std::uint8_t, 2> unterminated{12, 'h'};
  const auto no_handle = observe(unterminated);
  assert(!no_handle.fields);
  assert(no_handle.cursor == unterminated.size());
  assert(no_handle.failed);
}

}  // namespace

int main() {
  every_fixed_field_is_owned_and_the_extension_remains_unread();
  packed_flags_signed_limits_and_discarded_integer_are_independent();
  every_truncated_inventory_boundary_keeps_incremental_values();
  every_progress_byte_and_later_integer_truncation_is_preserved();
  malformed_u32_diagnostics_do_not_reject_or_overread_the_fixed_fields();
  acceptance_alignment_and_replacement_match_the_header_boundary();
}

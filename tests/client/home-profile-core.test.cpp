#include "net/home_profile.hpp"
#include "net/packet_reader.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using florr::client::net::HomeProfileHeader;
using florr::client::net::HomeProfilePrefix;
using florr::client::net::PacketReader;
using florr::client::net::read_home_profile_header;
using florr::client::net::read_home_profile_prefix;

namespace {

struct Observation {
  std::optional<HomeProfilePrefix> prefix;
  std::uint32_t cursor;
  std::uint32_t bit_cursor;
  std::size_t remaining;
  bool failed;
};

Observation observe(std::span<const std::uint8_t> input,
                    std::uint32_t cursor = 0,
                    std::uint32_t bit_cursor = 0) {
  PacketReader reader(std::as_bytes(input), cursor, bit_cursor);
  auto prefix = read_home_profile_prefix(reader);
  return {std::move(prefix), reader.cursor(), reader.bit_cursor(),
          reader.remaining(), reader.failed()};
}

struct HeaderObservation {
  std::optional<HomeProfileHeader> header;
  std::uint32_t cursor;
  std::uint32_t bit_cursor;
  std::size_t remaining;
  bool failed;
};

HeaderObservation observe_header(std::span<const std::uint8_t> input,
                                 std::uint32_t cursor = 0,
                                 std::uint32_t bit_cursor = 0) {
  PacketReader reader(std::as_bytes(input), cursor, bit_cursor);
  auto header = read_home_profile_header(reader);
  return {std::move(header), reader.cursor(), reader.bit_cursor(),
          reader.remaining(), reader.failed()};
}

void append_unsigned(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
  do {
    auto byte = static_cast<std::uint8_t>(value & 127);
    value >>= 7;
    bytes.push_back(static_cast<std::uint8_t>(byte | (value ? 128 : 0)));
  } while (value);
}

void append_signed(std::vector<std::uint8_t>& bytes, std::int64_t value) {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  append_unsigned(bytes, (bits << 1) ^ (std::uint64_t{0} - (bits >> 63)));
}

void append_string(std::vector<std::uint8_t>& bytes, std::string_view value) {
  bytes.insert(bytes.end(), value.begin(), value.end());
  bytes.push_back(0);
}

std::vector<std::uint8_t> header_input(
    std::string_view handle = "handle", std::string_view support_pin = "pin",
    std::string_view nickname = "name",
    std::optional<std::uint64_t> ban_until = std::nullopt,
    bool flag_after_ban = false, std::int64_t first_signed_counter = 0,
    std::int64_t experience = 0) {
  std::vector<std::uint8_t> bytes{12};
  append_string(bytes, handle);
  append_string(bytes, support_pin);
  append_string(bytes, nickname);
  if (ban_until) {
    bytes.push_back(1);
    append_unsigned(bytes, *ban_until);
    bytes.push_back(flag_after_ban ? 1 : 0);
  } else {
    bytes.push_back(flag_after_ban ? 2 : 0);
  }
  append_signed(bytes, first_signed_counter);
  append_signed(bytes, experience);
  return bytes;
}

void minimal_empty_handle_is_a_prefix() {
  const std::array<std::uint8_t, 2> input{12, 0};
  const auto result = observe(input);
  assert(result.prefix);
  assert(result.prefix->public_handle.empty());
  assert(result.cursor == 2);
  assert(result.bit_cursor == 0);
  assert(result.remaining == 0);
  assert(!result.failed);
}

void unsupported_versions_do_not_read_a_handle() {
  for (std::uint8_t version = 0; version < 128; ++version) {
    if (version == 12) continue;
    const std::array<std::uint8_t, 3> input{version, 'x', 0};
    const auto result = observe(input);
    assert(!result.prefix);
    assert(result.cursor == 1);
    assert(result.remaining == 2);
    assert(!result.failed);
  }

  const std::array<std::uint8_t, 3> multibyte{0x80, 1, 0};
  const auto result = observe(multibyte);
  assert(!result.prefix);
  assert(result.cursor == 2);
  assert(result.remaining == 1);
  assert(!result.failed);
}

void missing_or_unterminated_prefixes_are_not_installed() {
  const std::array<std::uint8_t, 5> input{12, 'a', 'b', 'c', 0};
  for (std::size_t length = 0; length < input.size(); ++length) {
    const auto result = observe(std::span(input).first(length));
    assert(!result.prefix);
    assert(result.cursor == length);
    assert(result.bit_cursor == 0);
    assert(result.remaining == 0);
    assert(result.failed);
  }

  const std::array<std::uint8_t, 1> unsupported{11};
  const auto result = observe(unsupported);
  assert(!result.prefix);
  assert(result.cursor == 1);
  assert(!result.failed);
}

void the_remainder_is_not_a_complete_profile() {
  const std::array<std::uint8_t, 7> input{12, 'a', 'b', 'c', 0, 0xff, 0x80};
  const auto result = observe(input);
  assert(result.prefix);
  assert(result.prefix->public_handle == "abc");
  assert(result.cursor == 5);
  assert(result.remaining == 2);
  assert(!result.failed);
}

void the_handle_owns_unmodified_bytes() {
  for (const auto length : {0u, 10u, 11u, 32u, 256u}) {
    std::vector<std::uint8_t> input(length + 2, 'x');
    input.front() = 12;
    input.back() = 0;
    auto result = observe(input);
    assert(result.prefix);
    assert(result.prefix->public_handle == std::string(length, 'x'));
    input.assign(input.size(), 0);
    assert(result.prefix->public_handle == std::string(length, 'x'));
  }

  const std::array<std::uint8_t, 5> input{12, 0xff, 0xc0, 0x80, 0};
  const auto result = observe(input);
  assert(result.prefix);
  assert(result.prefix->public_handle.size() == 3);
  assert(static_cast<std::uint8_t>(result.prefix->public_handle[0]) == 0xff);
  assert(static_cast<std::uint8_t>(result.prefix->public_handle[1]) == 0xc0);
  assert(static_cast<std::uint8_t>(result.prefix->public_handle[2]) == 0x80);
}

void prefix_result_replaces_an_older_prefix() {
  const std::array<std::uint8_t, 5> first{12, 'o', 'l', 'd', 0};
  auto current = observe(first).prefix;
  assert(current);

  const std::array<std::uint8_t, 2> invalid{11, 0};
  current = observe(invalid).prefix;
  assert(!current);

  const std::array<std::uint8_t, 2> empty{12, 0};
  current = observe(empty).prefix;
  assert(current);
  assert(current->public_handle.empty());
}

void byte_alignment_and_nonzero_cursors_are_preserved() {
  const std::array<std::uint8_t, 5> input{0xff, 12, 'x', 0, 0xaa};
  for (std::uint32_t bit = 1; bit < 8; ++bit) {
    const auto result = observe(input, 0, bit);
    assert(result.prefix);
    assert(result.prefix->public_handle == "x");
    assert(result.cursor == 4);
    assert(result.bit_cursor == 0);
    assert(result.remaining == 1);
    assert(!result.failed);
  }
  const auto result = observe(input, 1);
  assert(result.prefix);
  assert(result.cursor == 4);
  assert(result.bit_cursor == 0);
  assert(!result.failed);

  const auto missing = observe(std::span(input).first(1), 0, 1);
  assert(!missing.prefix);
  assert(missing.cursor == 1);
  assert(missing.bit_cursor == 0);
  assert(missing.failed);
}

void version_acceptance_and_reader_diagnostics_are_distinct() {
  const std::array<std::uint8_t, 3> noncanonical{0x8c, 0, 0};
  const auto accepted = observe(noncanonical);
  assert(accepted.prefix);
  assert(accepted.cursor == 3);
  assert(!accepted.failed);

  // f2545 uses the recovered u32 value without validating the fifth byte.
  const std::array<std::uint8_t, 6> oversized{0x8c, 0x80, 0x80,
                                             0x80, 0x10, 0};
  const auto diagnosed = observe(oversized);
  assert(diagnosed.prefix);
  assert(diagnosed.prefix->public_handle.empty());
  assert(diagnosed.cursor == 6);
  assert(diagnosed.failed);
}

void header_stops_before_the_first_inventory_counter() {
  auto bytes = header_input("public", "support", "nickname", 1700000000,
                            true, -65, 1234567);
  const auto boundary = bytes.size();
  append_unsigned(bytes, 0x12345);
  append_unsigned(bytes, 0x1abcde);
  PacketReader reader(std::as_bytes(std::span(bytes)));
  const auto result = read_home_profile_header(reader);
  assert(result);
  assert(result->public_handle == "public");
  assert(result->support_pin == "support");
  assert(result->nickname == "nickname");
  assert(result->ban_until == 1700000000);
  assert(result->flag_after_ban);
  assert(result->first_signed_counter == -65);
  assert(result->experience == 1234567);
  assert(reader.cursor() == boundary);
  assert(reader.bit_cursor() == 0);
  assert(reader.remaining() == bytes.size() - boundary);
  assert(!reader.failed());
  assert(reader.read_varuint32() == 0x12345);
  assert(reader.read_varuint32() == 0x1abcde);
}

void header_packed_fields_and_integer_boundaries_are_preserved() {
  const std::array<std::optional<std::uint64_t>, 5> expiry{
      std::nullopt, 0, 127, 128, std::numeric_limits<std::uint64_t>::max()};
  const std::array<std::int64_t, 7> counters{
      std::numeric_limits<std::int64_t>::min(), -65, -1, 0, 1, 64,
      std::numeric_limits<std::int64_t>::max()};
  for (const auto ban : expiry) {
    for (const auto flag : {false, true}) {
      for (const auto first : counters) {
        for (const auto experience : counters) {
          const auto bytes = header_input("", "", "", ban, flag,
                                          first, experience);
          const auto result = observe_header(bytes);
          assert(result.header);
          assert(result.header->public_handle.empty());
          assert(result.header->support_pin.empty());
          assert(result.header->nickname.empty());
          assert(result.header->ban_until == ban);
          assert(result.header->flag_after_ban == flag);
          assert(result.header->first_signed_counter == first);
          assert(result.header->experience == experience);
          assert(result.cursor == bytes.size());
          assert(result.bit_cursor == 0);
          assert(result.remaining == 0);
          assert(!result.failed);
        }
      }
    }
  }
}

void later_truncations_preserve_the_header_and_native_fallbacks() {
  const std::array<std::uint8_t, 15> input{
      12, 'h', 0, 'p', 0, 'n', 0, 1, 0xac, 2, 1, 0x81, 1, 0x8f, 1};
  for (std::size_t length = 0; length <= input.size(); ++length) {
    const auto result = observe_header(std::span(input).first(length));
    assert(result.header.has_value() == (length >= 3));
    assert(result.cursor == length);
    assert(result.bit_cursor == 0);
    assert(result.remaining == 0);
    assert(result.failed == (length < input.size()));
    if (!result.header) continue;
    assert(result.header->public_handle == "h");
    assert(result.header->support_pin == (length >= 4 ? "p" : ""));
    assert(result.header->nickname == (length >= 6 ? "n" : ""));
    if (length >= 8) {
      assert(result.header->ban_until == (length >= 10 ? 300u
                                         : length >= 9 ? 44u : 0u));
    } else {
      assert(!result.header->ban_until);
    }
    assert(result.header->flag_after_ban == (length >= 11));
    assert(result.header->first_signed_counter ==
           (length >= 13 ? -65 : length >= 12 ? -1 : 0));
    assert(result.header->experience ==
           (length >= 15 ? -72 : length >= 14 ? -8 : 0));
  }
}

void later_strings_are_owned_even_without_a_terminator() {
  for (const auto length : {0u, 10u, 11u, 32u, 256u}) {
    for (const auto missing_nickname : {false, true}) {
      auto bytes = header_input(std::string(length, 'h'),
                                std::string(length, 'p'),
                                std::string(length, 'n'));
      const auto complete = observe_header(bytes);
      assert(complete.header);
      assert(!complete.failed);
      const auto truncated_length = 1 + (length + 1) *
          (missing_nickname ? 2 : 1) + length;
      bytes.resize(truncated_length);
      auto result = observe_header(bytes);
      assert(result.header);
      assert(result.failed);
      assert(result.header->public_handle == std::string(length, 'h'));
      assert(result.header->support_pin == std::string(length, 'p'));
      assert(result.header->nickname ==
             (missing_nickname ? std::string(length, 'n') : ""));
      bytes.assign(bytes.size(), 0);
      assert(result.header->public_handle == std::string(length, 'h'));
      assert(result.header->support_pin == std::string(length, 'p'));
      assert(result.header->nickname ==
             (missing_nickname ? std::string(length, 'n') : ""));
    }
  }
  const std::string raw{static_cast<char>(0xff), static_cast<char>(0xc0),
                        static_cast<char>(0x80)};
  auto bytes = header_input(raw, raw, raw);
  const auto result = observe_header(bytes);
  assert(result.header);
  assert(result.header->public_handle == raw);
  assert(result.header->support_pin == raw);
  assert(result.header->nickname == raw);
  assert(!result.failed);
}

void header_version_gate_and_reader_diagnostics_are_distinct() {
  for (std::uint8_t version = 0; version < 128; ++version) {
    if (version == 12) continue;
    const std::array<std::uint8_t, 3> bytes{version, 'x', 0};
    const auto result = observe_header(bytes);
    assert(!result.header);
    assert(result.cursor == 1);
    assert(result.remaining == 2);
    assert(!result.failed);
  }

  const auto payload = header_input();
  std::vector<std::uint8_t> oversized{0x8c, 0x80, 0x80, 0x80, 0x10};
  oversized.insert(oversized.end(), payload.begin() + 1, payload.end());
  const auto result = observe_header(oversized);
  assert(result.header);
  assert(result.header->public_handle == "handle");
  assert(result.header->support_pin == "pin");
  assert(result.header->nickname == "name");
  assert(result.cursor == oversized.size());
  assert(result.failed);
}

void header_alignment_and_optional_replacement_are_preserved() {
  auto bytes = header_input();
  bytes.insert(bytes.begin(), 0xff);
  bytes.push_back(0xa5);
  for (std::uint32_t bit = 1; bit < 8; ++bit) {
    const auto result = observe_header(bytes, 0, bit);
    assert(result.header);
    assert(result.header->public_handle == "handle");
    assert(result.header->support_pin == "pin");
    assert(result.header->nickname == "name");
    assert(result.cursor == bytes.size() - 1);
    assert(result.bit_cursor == 0);
    assert(result.remaining == 1);
    assert(!result.failed);
  }
  auto current = observe_header(bytes, 1).header;
  assert(current);
  const std::array<std::uint8_t, 2> invalid{11, 0};
  current = observe_header(invalid).header;
  assert(!current);
  const std::array<std::uint8_t, 2> empty{12, 0};
  current = observe_header(empty).header;
  assert(current);
  assert(current->public_handle.empty());
  assert(current->support_pin.empty());
  assert(current->nickname.empty());
}

}  // namespace

int main() {
  minimal_empty_handle_is_a_prefix();
  unsupported_versions_do_not_read_a_handle();
  missing_or_unterminated_prefixes_are_not_installed();
  the_remainder_is_not_a_complete_profile();
  the_handle_owns_unmodified_bytes();
  prefix_result_replaces_an_older_prefix();
  byte_alignment_and_nonzero_cursors_are_preserved();
  version_acceptance_and_reader_diagnostics_are_distinct();
  header_stops_before_the_first_inventory_counter();
  header_packed_fields_and_integer_boundaries_are_preserved();
  later_truncations_preserve_the_header_and_native_fallbacks();
  later_strings_are_owned_even_without_a_terminator();
  header_version_gate_and_reader_diagnostics_are_distinct();
  header_alignment_and_optional_replacement_are_preserved();
}

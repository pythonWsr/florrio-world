#include "net/localized_arguments.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

using namespace florr::client::net;

namespace {
using Bytes = std::vector<std::byte>;

void byte(Bytes& bytes, std::uint8_t value) {
  bytes.push_back(static_cast<std::byte>(value));
}

void varuint(Bytes& bytes, std::uint32_t value) {
  do {
    const auto part = static_cast<std::uint8_t>(value & 127u);
    value >>= 7;
    byte(bytes, static_cast<std::uint8_t>(part | (value ? 128u : 0u)));
  } while (value);
}

void float64(Bytes& bytes, double value) {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  for (std::uint32_t index = 0; index < 8; ++index) {
    byte(bytes, static_cast<std::uint8_t>(bits >> (index * 8)));
  }
}

void primitives() {
  const std::array bytes{std::byte{1}, std::byte{'o'}, std::byte{'k'}, std::byte{},
                         std::byte{42}};
  PacketReader reader(bytes);
  assert(reader.remaining() == bytes.size());
  assert(reader.read_bit() == 1);
  assert(reader.remaining() == bytes.size() - 1);
  assert(reader.read_cstring() == "ok");
  assert(reader.cursor() == 4);
  assert(reader.bit_cursor() == 0);
  assert(reader.read_byte() == 42);
  assert(!reader.failed());
  assert(reader.read_byte() == 0);
  assert(reader.failed());

  PacketReader invalid(bytes, 0, 8);
  assert(invalid.failed());
  PacketReader past_end(bytes, 100);
  assert(past_end.remaining() == 0);
  assert(past_end.failed());
  assert(past_end.read_cstring().empty());
  assert(past_end.failed());

  const std::array unterminated{std::byte{'a'}, std::byte{'b'}};
  PacketReader string_reader(unterminated);
  assert(string_reader.read_cstring() == "ab");
  assert(string_reader.failed());
  assert(string_reader.cursor() == 2);

  const std::array limited{std::byte{'a'}, std::byte{'b'}, std::byte{}};
  PacketReader limited_reader(limited);
  assert(limited_reader.read_cstring(2) == "ab");
  assert(limited_reader.failed());
  assert(limited_reader.cursor() == 2);
  PacketReader exact_reader(limited);
  assert(exact_reader.read_cstring(3) == "ab");
  assert(!exact_reader.failed());

  for (const auto value : {0.0, -0.0, 12.5, std::numeric_limits<double>::infinity(),
                           std::bit_cast<double>(std::uint64_t{0x7ff8000000001234})}) {
    Bytes encoded;
    float64(encoded, value);
    PacketReader double_reader(encoded);
    assert(std::bit_cast<std::uint64_t>(double_reader.read_float64()) ==
           std::bit_cast<std::uint64_t>(value));
    assert(!double_reader.failed());
    encoded.pop_back();
    PacketReader short_reader(encoded);
    assert(short_reader.read_float64() == 0);
    assert(short_reader.failed());
    assert(short_reader.cursor() == 0);
  }
}

void variable_boundaries() {
  for (const auto value : {0u, 1u, 127u, 128u, 16383u, 16384u, 0x0fffffffu,
                           0xffffffffu}) {
    Bytes bytes;
    varuint(bytes, value);
    PacketReader reader(bytes);
    assert(reader.read_varuint32() == value);
    assert(!reader.failed());
    assert(reader.remaining() == 0);
    for (std::size_t length = 0; length < bytes.size(); ++length) {
      PacketReader truncated(std::span(bytes).first(length));
      (void)truncated.read_varuint32();
      assert(truncated.failed());
    }
  }

  const std::array overflows{
      Bytes{std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255},
            std::byte{16}},
      Bytes{std::byte{128}, std::byte{128}, std::byte{128}, std::byte{128},
            std::byte{128}, std::byte{}},
  };
  for (const auto& bytes : overflows) {
    PacketReader reader(bytes);
    (void)reader.read_varuint32();
    assert(reader.failed());
    assert(reader.cursor() == 5);
  }

  Bytes widest(9, std::byte{255});
  widest.push_back(std::byte{1});
  PacketReader widest_reader(widest);
  assert(widest_reader.read_varuint64() ==
         std::numeric_limits<std::uint64_t>::max());
  assert(!widest_reader.failed());
  for (std::size_t length = 0; length < widest.size(); ++length) {
    PacketReader truncated(std::span(widest).first(length));
    (void)truncated.read_varuint64();
    assert(truncated.failed());
  }
  widest.back() = std::byte{2};
  PacketReader overflowing(widest);
  (void)overflowing.read_varuint64();
  assert(overflowing.failed());
  widest.back() = std::byte{0x81};
  widest.push_back(std::byte{0});
  PacketReader overlong(widest);
  (void)overlong.read_varuint64();
  assert(overlong.failed());
}

void all_argument_kinds() {
  Bytes bytes;
  varuint(bytes, 6);
  varuint(bytes, 3);
  varuint(bytes, std::numeric_limits<std::uint32_t>::max());
  varuint(bytes, 7);
  varuint(bytes, std::numeric_limits<std::uint32_t>::max());
  varuint(bytes, 10);
  float64(bytes, -123.25);
  varuint(bytes, 11);
  for (const auto value : {'h', 'i', '\0'}) byte(bytes, value);
  varuint(bytes, 12);
  varuint(bytes, 84);
  byte(bytes, 8);
  varuint(bytes, 15);
  varuint(bytes, 118);
  byte(bytes, 9);
  byte(bytes, 99);

  PacketReader reader(bytes);
  const auto decoded = decode_localized_arguments(reader);
  assert(decoded.ok());
  assert(decoded.arguments.size() == 6);
  assert(std::get<std::int32_t>(decoded.arguments[0]) ==
         std::numeric_limits<std::int32_t>::min());
  assert(std::get<std::uint32_t>(decoded.arguments[1]) ==
         std::numeric_limits<std::uint32_t>::max());
  assert(std::get<double>(decoded.arguments[2]) == -123.25);
  assert(std::get<std::string>(decoded.arguments[3]) == "hi");
  const auto mob = std::get<TranslationEntity>(decoded.arguments[4]);
  assert(mob.kind == TranslationEntity::Kind::mob);
  assert(mob.type == 84 && mob.rarity == 8);
  const auto petal = std::get<TranslationEntity>(decoded.arguments[5]);
  assert(petal.kind == TranslationEntity::Kind::petal);
  assert(petal.type == 118 && petal.rarity == 9);
  assert(reader.remaining() == 1);
  assert(reader.read_byte() == 99);
  assert(!reader.failed());

  Bytes empty{std::byte{}};
  PacketReader empty_reader(empty);
  const auto no_arguments = decode_localized_arguments(empty_reader);
  assert(no_arguments.ok() && no_arguments.arguments.empty());

  Bytes full;
  varuint(full, maximum_localized_arguments);
  for (std::uint32_t index = 0; index < maximum_localized_arguments; ++index) {
    varuint(full, 7);
    varuint(full, index);
  }
  PacketReader full_reader(full);
  const auto maximum_arguments = decode_localized_arguments(full_reader);
  assert(maximum_arguments.ok());
  assert(maximum_arguments.arguments.size() == maximum_localized_arguments);
  assert(full_reader.remaining() == 0);
}

void malformed_inputs() {
  const std::array cases{
      Bytes{},
      Bytes{std::byte{128}},
      Bytes{std::byte{1}},
      Bytes{std::byte{1}, std::byte{3}},
      Bytes{std::byte{1}, std::byte{7}, std::byte{128}},
      Bytes{std::byte{1}, std::byte{10}, std::byte{}},
      Bytes{std::byte{1}, std::byte{11}, std::byte{'x'}},
      Bytes{std::byte{1}, std::byte{12}, std::byte{3}},
      Bytes{std::byte{1}, std::byte{15}, std::byte{3}},
      Bytes{std::byte{2}, std::byte{7}, std::byte{1}, std::byte{11}},
      Bytes{std::byte{1}, std::byte{7}, std::byte{255}, std::byte{255},
            std::byte{255}, std::byte{255}, std::byte{31}},
  };
  for (const auto& bytes : cases) {
    PacketReader reader(bytes);
    const auto decoded = decode_localized_arguments(reader);
    assert(!decoded.ok());
    assert(decoded.error == LocalizedArgumentError::malformed_packet);
    assert(decoded.arguments.empty());
    assert(reader.failed());
  }

  Bytes unknown{std::byte{2}, std::byte{7}, std::byte{1}, std::byte{99}};
  PacketReader unknown_reader(unknown);
  const auto unsupported = decode_localized_arguments(unknown_reader);
  assert(unsupported.error == LocalizedArgumentError::unsupported_tag);
  assert(unsupported.arguments.empty());
  assert(!unknown_reader.failed());

  Bytes too_many;
  varuint(too_many, maximum_localized_arguments + 1);
  PacketReader count_reader(too_many);
  const auto exceeded_count = decode_localized_arguments(count_reader);
  assert(exceeded_count.error == LocalizedArgumentError::too_many_arguments);
  assert(exceeded_count.arguments.empty());
  assert(!count_reader.failed());

  Bytes exact{std::byte{1}, std::byte{11}};
  exact.resize(maximum_localized_argument_bytes - 1, std::byte{'x'});
  exact.push_back(std::byte{});
  PacketReader exact_reader(exact);
  const auto exact_result = decode_localized_arguments(exact_reader);
  assert(exact_result.ok());
  assert(std::get<std::string>(exact_result.arguments[0]).size() ==
         maximum_localized_argument_bytes - 3);
  assert(!exact_reader.failed());

  Bytes excessive{std::byte{1}, std::byte{11}};
  excessive.resize(maximum_localized_argument_bytes, std::byte{'x'});
  excessive.push_back(std::byte{});
  PacketReader size_reader(excessive);
  const auto exceeded_size = decode_localized_arguments(size_reader);
  assert(exceeded_size.error == LocalizedArgumentError::message_too_large);
  assert(exceeded_size.arguments.empty());
  assert(size_reader.cursor() == maximum_localized_argument_bytes);
  assert(size_reader.failed());
}
}  // namespace

int main() {
  primitives();
  variable_boundaries();
  all_argument_kinds();
  malformed_inputs();
}

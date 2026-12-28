#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string_view>

#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"

using florr::client::net::PacketReader;
using florr::client::net::PacketWriter;
using florr::client::net::TypeRarity;

namespace {

void byte_roundtrip() {
  std::array<std::byte, 4> storage{};
  PacketWriter writer(storage);
  assert(writer.size() == 0);
  assert(writer.remaining() == storage.size());
  assert(writer.bytes().empty());
  assert(!writer.failed());

  assert(writer.write_byte(0));
  assert(writer.write_byte(255));
  assert(writer.size() == 2);
  assert(writer.remaining() == 2);
  assert(writer.bytes()[0] == std::byte{});
  assert(writer.bytes()[1] == std::byte{0xff});

  PacketReader reader(writer.bytes());
  assert(reader.read_byte() == 0);
  assert(reader.read_byte() == 255);
  assert(!reader.failed());
}

void expect_varuint(std::uint32_t value,
                    std::initializer_list<std::uint8_t> expected) {
  std::array<std::byte, 5> storage{};
  PacketWriter writer(storage);
  assert(writer.write_varuint32(value));
  assert(writer.size() == expected.size());

  std::size_t index = 0;
  for (const auto byte : expected) {
    assert(writer.bytes()[index++] == static_cast<std::byte>(byte));
  }

  PacketReader reader(writer.bytes());
  assert(reader.read_varuint32() == value);
  assert(reader.remaining() == 0);
  assert(!reader.failed());
}

void varuint_boundaries() {
  expect_varuint(0, {0});
  expect_varuint(127, {127});
  expect_varuint(128, {128, 1});
  expect_varuint(16383, {255, 127});
  expect_varuint(16384, {128, 128, 1});
  expect_varuint(1u << 21, {128, 128, 128, 1});
  expect_varuint(1u << 28, {128, 128, 128, 128, 1});
  expect_varuint(std::numeric_limits<std::uint32_t>::max(),
                 {255, 255, 255, 255, 15});
}

void cstring_encoding() {
  std::array<std::byte, 32> storage{};
  PacketWriter writer(storage);
  assert(writer.write_cstring(""));
  assert(writer.bytes()[0] == std::byte{});
  assert(writer.write_cstring("abc"));
  assert(writer.write_cstring(std::string_view("ab\0cd", 5)));
  assert(writer.size() == 1 + 4 + 3);

  const auto bytes = writer.bytes();
  assert(bytes[1] == std::byte{'a'});
  assert(bytes[2] == std::byte{'b'});
  assert(bytes[3] == std::byte{'c'});
  assert(bytes[4] == std::byte{});
  assert(bytes[5] == std::byte{'a'});
  assert(bytes[6] == std::byte{'b'});
  assert(bytes[7] == std::byte{});

  PacketReader reader(bytes);
  assert(reader.read_cstring() == "");
  assert(reader.read_cstring() == "abc");
  assert(reader.read_cstring() == "ab");
  assert(!reader.failed());
}

void type_rarity_encoding() {
  {
    std::array<std::byte, 2> storage{};
    PacketWriter writer(storage);
    assert(writer.write_type_rarity(TypeRarity{0, 9}));
    assert(writer.size() == 1);
    assert(writer.bytes()[0] == std::byte{});
    PacketReader reader(writer.bytes());
    assert(reader.read_varuint32() == 0);
    assert(reader.remaining() == 0);
    assert(!reader.failed());
  }

  {
    std::array<std::byte, 3> storage{};
    PacketWriter writer(storage);
    assert(writer.write_type_rarity(TypeRarity{128, 7}));
    assert(writer.size() == 3);
    assert(writer.bytes()[0] == std::byte{0x80});
    assert(writer.bytes()[1] == std::byte{1});
    assert(writer.bytes()[2] == std::byte{7});
    PacketReader reader(writer.bytes());
    assert(reader.read_varuint32() == 128);
    assert(reader.read_byte() == 7);
    assert(!reader.failed());
  }

  {
    std::array<std::byte, 3> storage{};
    PacketWriter writer(storage);
    assert(writer.write_type_rarity(TypeRarity{255, 255}));
    assert(writer.size() == 3);
    assert(writer.bytes()[0] == std::byte{0xff});
    assert(writer.bytes()[1] == std::byte{1});
    assert(writer.bytes()[2] == std::byte{0xff});
  }

  {
    std::array<std::byte, 2> storage{};
    PacketWriter writer(storage);
    assert(writer.write_type_rarity(TypeRarity{118, 9}));
    PacketReader reader(writer.bytes());
    const auto pair = reader.read_petal_pair();
    assert(pair.type == 118 && pair.rarity == 9);
    assert(!reader.failed());
  }
}

void capacity_is_atomic_and_sticky() {
  {
    std::array<std::byte, 1> storage{std::byte{0xa5}};
    PacketWriter writer(storage);
    assert(!writer.write_varuint32(128));
    assert(writer.failed());
    assert(writer.size() == 0);
    assert(writer.bytes().empty());
    assert(storage[0] == std::byte{0xa5});
    assert(!writer.write_byte(1));
    assert(storage[0] == std::byte{0xa5});
    writer.reset();
    assert(!writer.failed());
    assert(writer.write_byte(1));
    assert(storage[0] == std::byte{1});
  }

  {
    std::array<std::byte, 2> storage{std::byte{0x11}, std::byte{0x22}};
    PacketWriter writer(storage);
    assert(!writer.write_type_rarity(TypeRarity{128, 3}));
    assert(writer.failed());
    assert(writer.size() == 0);
    assert(storage[0] == std::byte{0x11});
    assert(storage[1] == std::byte{0x22});
  }

  {
    std::array<std::byte, 3> storage{std::byte{0x11}, std::byte{0x22},
                                     std::byte{0x33}};
    PacketWriter writer(storage);
    assert(!writer.write_cstring("abcd"));
    assert(writer.failed());
    assert(writer.size() == 0);
    assert(storage[0] == std::byte{0x11});
    assert(storage[1] == std::byte{0x22});
    assert(storage[2] == std::byte{0x33});
  }
}

void reset_and_prefix() {
  std::array<std::byte, 4> storage{std::byte{7}, std::byte{8}, std::byte{9},
                                   std::byte{10}};
  PacketWriter writer(storage, 2);
  assert(writer.size() == 2);
  assert(writer.bytes()[0] == std::byte{7});
  assert(writer.bytes()[1] == std::byte{8});
  assert(writer.write_byte(11));
  assert(writer.size() == 3);

  writer.reset(1);
  assert(!writer.failed());
  assert(writer.size() == 1);
  assert(writer.write_byte(12));
  assert(writer.bytes()[1] == std::byte{12});

  PacketWriter invalid(storage, storage.size() + 1);
  assert(invalid.failed());
  assert(invalid.size() == 0);
  assert(invalid.bytes().empty());
  assert(invalid.remaining() == storage.size());
}

void mixed_wire_order() {
  std::array<std::byte, 16> storage{};
  PacketWriter writer(storage);
  assert(writer.write_byte(20));
  assert(writer.write_varuint32(300));
  assert(writer.write_cstring("ok"));
  assert(writer.write_type_rarity(TypeRarity{4, 6}));

  PacketReader reader(writer.bytes());
  assert(reader.read_byte() == 20);
  assert(reader.read_varuint32() == 300);
  assert(reader.read_cstring() == "ok");
  const auto pair = reader.read_petal_pair();
  assert(pair.type == 4 && pair.rarity == 6);
  assert(reader.remaining() == 0);
  assert(!reader.failed());
}

}  // namespace

int main() {
  byte_roundtrip();
  varuint_boundaries();
  cstring_encoding();
  type_rarity_encoding();
  capacity_is_atomic_and_sticky();
  reset_and_prefix();
  mixed_wire_order();
}

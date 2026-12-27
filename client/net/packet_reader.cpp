#include "net/packet_reader.hpp"

#include <bit>

namespace florr::client::net {

std::uint32_t PacketReader::align() const noexcept {
  if (!memory_.load<std::uint32_t>(address_, 12)) {
    return memory_.load<std::uint32_t>(address_, 8);
  }
  memory_.store<std::uint32_t>(address_, 12, 0);
  const auto cursor = memory_.load<std::uint32_t>(address_, 8) + 1;
  memory_.store<std::uint32_t>(address_, 8, cursor);
  return cursor;
}

PacketReader::Input PacketReader::begin_variable() const noexcept {
  // f1234/f1283 capture these fields before discarding a partial bit byte.
  const auto data = memory_.load<std::uint32_t>(address_);
  const auto length = memory_.load<std::uint32_t>(address_, 4);
  return {data, length, align()};
}

bool PacketReader::take(Input& input, std::uint8_t& value) const noexcept {
  const auto cursor = input.cursor;
  const auto next = cursor + 1;
  if (next > input.length) {
    value = 0;
    return false;
  }
  input.cursor = next;
  memory_.store<std::uint32_t>(address_, 8, next);
  value = memory_.load<std::uint8_t>(input.data + cursor);
  return true;
}

PacketReader::Variable32 PacketReader::variable32(Input& input, bool low_byte_only) const noexcept {
  std::uint8_t byte;
  if (!take(input, byte)) return {0, false};
  std::uint32_t value = byte & 127;
  for (std::uint32_t shift = 7; (byte & 128) && input.cursor != input.length;
       shift += 7) {
    // f479/f856 discard the fifth byte without loading its unused payload.
    if (shift == 28 && low_byte_only) {
      const auto next = input.cursor + 1;
      if (next <= input.length) {
        input.cursor = next;
        memory_.store<std::uint32_t>(address_, 8, next);
      }
      break;
    }
    if (!take(input, byte)) break;
    if (shift == 28) {
      value |= static_cast<std::uint32_t>(byte) << 28;
      break;
    }
    value |= static_cast<std::uint32_t>(byte & 127) << shift;
  }
  return {value, true};
}

// Unsigned accumulation shared by f1234 and the inlined f1538/f1568 readers.
std::uint32_t PacketReader::read_varuint32() const noexcept {
  auto input = begin_variable();
  return variable32(input).value;
}

// f1234: zigzag decoding is applied even when the encoded value was truncated.
std::int32_t PacketReader::read_varint32() const noexcept {
  const auto value = read_varuint32();
  return std::bit_cast<std::int32_t>((0u - (value & 1)) ^ (value >> 1));
}

// Unsigned accumulation stage of f1283, including the tenth-byte truncation.
std::uint64_t PacketReader::read_varuint64() const noexcept {
  auto input = begin_variable();
  std::uint64_t value = 0;
  for (std::uint32_t shift = 0; shift <= 63; shift += 7) {
    std::uint8_t byte;
    if (!take(input, byte)) break;
    value |= static_cast<std::uint64_t>(byte & 127) << shift;
    if (!(byte & 128) || input.cursor == input.length) break;
  }
  return value;
}

// f1283.
std::int64_t PacketReader::read_varint64() const noexcept {
  const auto value = read_varuint64();
  return std::bit_cast<std::int64_t>((std::uint64_t{0} - (value & 1)) ^ (value >> 1));
}

// f1568, aligned byte sequence at body lines +7843..7885.
std::uint8_t PacketReader::read_byte() const noexcept {
  const auto cursor = align();
  const auto next = cursor + 1;
  if (next > memory_.load<std::uint32_t>(address_, 4)) return 0;
  memory_.store<std::uint32_t>(address_, 8, next);
  const auto data = memory_.load<std::uint32_t>(address_);
  return memory_.load<std::uint8_t>(data + cursor);
}

// f2545, LSB-first bit sequence at body lines +1524..1564.
std::uint32_t PacketReader::read_bit() const noexcept {
  const auto cursor = memory_.load<std::uint32_t>(address_, 8);
  const auto next = cursor + 1;
  if (next > memory_.load<std::uint32_t>(address_, 4)) return 0;
  const auto data = memory_.load<std::uint32_t>(address_);
  const auto byte = memory_.load<std::uint8_t>(data + cursor);
  const auto bit = memory_.load<std::uint32_t>(address_, 12);
  const auto next_bit = bit + 1;
  memory_.store<std::uint32_t>(address_, 12, next_bit);
  const auto value = (static_cast<std::uint32_t>(byte) >> (bit & 31)) & 1;
  if (next_bit == 8) {
    memory_.store<std::uint32_t>(address_, 12, 0);
    memory_.store<std::uint32_t>(address_, 8, next);
  }
  return value;
}

// f1568, fixed little-endian word sequence at body lines +1414..1501.
std::uint32_t PacketReader::read_fixed_u32() const noexcept {
  const auto cursor = align();
  const auto end = cursor + 4;
  if (end > memory_.load<std::uint32_t>(address_, 4)) return 0;
  memory_.store<std::uint32_t>(address_, 8, cursor + 1);
  const auto data = memory_.load<std::uint32_t>(address_);
  const auto first = memory_.load<std::uint8_t>(data + cursor);
  memory_.store<std::uint32_t>(address_, 8, cursor + 2);
  const auto second = memory_.load<std::uint8_t>(data + (cursor + 1));
  memory_.store<std::uint32_t>(address_, 8, cursor + 3);
  const auto third = memory_.load<std::uint8_t>(data + (cursor + 2));
  memory_.store<std::uint32_t>(address_, 8, end);
  const auto fourth = memory_.load<std::uint8_t>(data + (cursor + 3));
  return static_cast<std::uint32_t>(first) |
         (static_cast<std::uint32_t>(second) << 8) |
         (static_cast<std::uint32_t>(third) << 16) |
         (static_cast<std::uint32_t>(fourth) << 24);
}

// f1568 rotates the on-wire entity word by fifteen bits after reading it.
std::uint32_t PacketReader::read_entity_handle() const noexcept {
  return std::rotl(read_fixed_u32(), 15);
}

// f1568, sanitized f32 sequence at body lines +4588..4647.
float PacketReader::read_finite_float32() const noexcept {
  const auto cursor = align();
  const auto end = cursor + 4;
  if (end > memory_.load<std::uint32_t>(address_, 4)) return 0.0f;
  const auto data = memory_.load<std::uint32_t>(address_);
  const auto value = memory_.load<float>(data + cursor);
  memory_.store<std::uint32_t>(address_, 8, end);
  const auto exponent = (std::bit_cast<std::uint32_t>(value) >> 23) & 255;
  return exponent == 0 || exponent == 255 ? 0.0f : value;
}

void PacketReader::read_type_rarity(
    std::uint32_t destination, std::uint8_t maximum_type) const noexcept {
  auto input = begin_variable();
  const auto encoded = variable32(input, true);
  if (!encoded.present) {
    memory_.store<std::uint16_t>(destination, 0, 0);
    return;
  }

  const auto type = static_cast<std::uint8_t>(encoded.value);
  memory_.store<std::uint8_t>(destination, 0, type);
  std::uint8_t rarity = 0;
  if (type) take(input, rarity);
  memory_.store<std::uint8_t>(destination, 1, rarity);
  if (!type || type > maximum_type || rarity >= 10) {
    memory_.store<std::uint16_t>(destination, 0, 0);
  }
}

// f479: the packed result is {petal type:u8, rarity:u8}.
void PacketReader::read_petal_pair(std::uint32_t destination) const noexcept {
  read_type_rarity(destination, 118);
}

// f856: the packed result is {mob type:u8, rarity:u8}.
void PacketReader::read_mob_pair(std::uint32_t destination) const noexcept {
  read_type_rarity(destination, 84);
}

// f597: consume a length-delimited payload and keep its first byte's low bit.
void PacketReader::read_length_prefixed_bool(std::uint32_t destination) const noexcept {
  const auto data = memory_.load<std::uint32_t>(address_);
  const auto length = memory_.load<std::uint32_t>(address_, 4);
  std::uint32_t cursor;
  if (memory_.load<std::uint32_t>(address_, 12)) {
    memory_.store<std::uint32_t>(address_, 12, 0);
    cursor = memory_.load<std::uint32_t>(address_, 8) + 1;
  } else {
    cursor = memory_.load<std::uint32_t>(address_, 8);
  }
  // Unlike begin_variable(), f597 defers the aligned cursor store until a read succeeds.
  Input input{data, length, cursor};
  const auto requested = variable32(input).value;
  const auto remaining = length - input.cursor;
  const auto count = remaining < requested ? remaining : requested;
  memory_.store<std::uint32_t>(address_, 8, input.cursor + count);
  const auto value = count ? memory_.load<std::uint8_t>(data + input.cursor) & 1 : 0;
  memory_.store<std::uint8_t>(destination, 0, static_cast<std::uint8_t>(value));
}

}  // namespace florr::client::net

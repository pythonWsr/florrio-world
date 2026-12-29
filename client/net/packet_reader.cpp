#include "net/packet_reader.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace florr::client::net {

std::uint8_t PacketReader::byte_at(std::uint32_t index) const noexcept {
  if (index >= bytes_.size()) return 0;
  return std::to_integer<std::uint8_t>(bytes_[index]);
}

std::uint32_t PacketReader::align() noexcept {
  if (!bit_cursor_) return cursor_;
  bit_cursor_ = 0;
  if (cursor_ == std::numeric_limits<std::uint32_t>::max()) {
    failed_ = true;
    return cursor_;
  }
  ++cursor_;
  return cursor_;
}

std::size_t PacketReader::remaining() const noexcept {
  const auto position = static_cast<std::size_t>(cursor_) + (bit_cursor_ ? 1 : 0);
  return position < bytes_.size() ? bytes_.size() - position : 0;
}

bool PacketReader::take(std::uint8_t& value) noexcept {
  const auto current = cursor_;
  if (current >= bytes_.size() ||
      current == std::numeric_limits<std::uint32_t>::max()) {
    value = 0;
    failed_ = true;
    return false;
  }
  cursor_ = current + 1;
  value = byte_at(current);
  return true;
}

PacketReader::Variable32 PacketReader::variable32(bool low_byte_only) noexcept {
  std::uint8_t byte{};
  (void)align();
  if (!take(byte)) return {};
  std::uint32_t value = byte & 127u;
  bool discarded_low_byte = false;
  for (std::uint32_t shift = 7; (byte & 128u) && cursor_ < bytes_.size();
       shift += 7) {
    if (shift == 28 && low_byte_only) {
      std::uint8_t discarded{};
      (void)take(discarded);
      discarded_low_byte = true;
      break;
    }
    if (!take(byte)) break;
    if (shift == 28) {
      value |= static_cast<std::uint32_t>(byte) << 28;
      if (byte > 15u) failed_ = true;
      break;
    }
    value |= static_cast<std::uint32_t>(byte & 127u) << shift;
  }
  if (!discarded_low_byte && (byte & 128u) && cursor_ >= bytes_.size()) failed_ = true;
  return {value, true};
}

std::uint32_t PacketReader::read_varuint32() noexcept {
  return variable32().value;
}

std::uint32_t PacketReader::read_sparse_delta() noexcept {
  const auto encoded = variable32();
  // An absent first tag byte is the sparse-list terminator, not field one.
  return (encoded.present ? encoded.value : 1u) ^ 1u;
}

std::int32_t PacketReader::read_varint32() noexcept {
  const auto value = read_varuint32();
  return std::bit_cast<std::int32_t>((0u - (value & 1u)) ^ (value >> 1));
}

std::uint64_t PacketReader::read_varuint64() noexcept {
  (void)align();
  std::uint64_t value = 0;
  for (std::uint32_t shift = 0; shift <= 63; shift += 7) {
    std::uint8_t byte{};
    if (!take(byte)) break;
    value |= static_cast<std::uint64_t>(byte & 127u) << shift;
    if (shift == 63 && (byte > 1u || (byte & 128u))) failed_ = true;
    if (!(byte & 128u)) break;
    if (cursor_ >= bytes_.size()) {
      failed_ = true;
      break;
    }
  }
  return value;
}

std::int64_t PacketReader::read_varint64() noexcept {
  const auto value = read_varuint64();
  return std::bit_cast<std::int64_t>((std::uint64_t{0} - (value & 1u)) ^
                                     (value >> 1));
}

std::uint8_t PacketReader::read_byte() noexcept {
  (void)align();
  std::uint8_t value{};
  (void)take(value);
  return value;
}

std::uint32_t PacketReader::read_bit() noexcept {
  const auto current = cursor_;
  const auto next = current + 1;
  if (current >= bytes_.size() || next > bytes_.size() || next < current) {
    failed_ = true;
    return 0;
  }
  const auto byte = byte_at(current);
  const auto bit = bit_cursor_;
  const auto next_bit = bit + 1;
  bit_cursor_ = next_bit;
  const auto value = (static_cast<std::uint32_t>(byte) >> (bit & 31u)) & 1u;
  if (next_bit == 8) {
    bit_cursor_ = 0;
    cursor_ = next;
  }
  return value;
}

std::uint16_t PacketReader::read_fixed_u16() noexcept {
  const auto current = align();
  if (remaining() < 2 ||
      current > std::numeric_limits<std::uint32_t>::max() - 2) {
    failed_ = true;
    return 0;
  }
  cursor_ = current + 2;
  return static_cast<std::uint16_t>(byte_at(current)) |
         (static_cast<std::uint16_t>(byte_at(current + 1)) << 8);
}

std::uint32_t PacketReader::read_fixed_u32() noexcept {
  const auto current = align();
  if (remaining() < 4 ||
      current > std::numeric_limits<std::uint32_t>::max() - 4) {
    failed_ = true;
    return 0;
  }
  cursor_ = current + 4;
  return static_cast<std::uint32_t>(byte_at(current)) |
         (static_cast<std::uint32_t>(byte_at(current + 1)) << 8) |
         (static_cast<std::uint32_t>(byte_at(current + 2)) << 16) |
         (static_cast<std::uint32_t>(byte_at(current + 3)) << 24);
}

std::uint32_t PacketReader::read_entity_handle() noexcept {
  return std::rotl(read_fixed_u32(), 15);
}

float PacketReader::read_finite_float32() noexcept {
  const auto value = std::bit_cast<float>(read_fixed_u32());
  const auto exponent = (std::bit_cast<std::uint32_t>(value) >> 23) & 255u;
  return exponent == 0 || exponent == 255 ? 0.0f : value;
}

double PacketReader::read_float64() noexcept {
  const auto current = align();
  if (remaining() < 8 ||
      current > std::numeric_limits<std::uint32_t>::max() - 8) {
    failed_ = true;
    return 0.0;
  }
  std::uint64_t bits{};
  for (std::uint32_t index = 0; index < 8; ++index) {
    bits |= static_cast<std::uint64_t>(byte_at(current + index)) << (index * 8);
  }
  cursor_ = current + 8;
  return std::bit_cast<double>(bits);
}

std::string_view PacketReader::read_cstring(std::size_t maximum_bytes) noexcept {
  (void)align();
  if (cursor_ > bytes_.size()) {
    failed_ = true;
    return {};
  }
  const auto count = std::min(remaining(), maximum_bytes);
  if (!count) {
    failed_ = true;
    return {};
  }
  const auto bytes = bytes_.subspan(cursor_, count);
  const auto terminator = std::find(bytes.begin(), bytes.end(), std::byte{});
  const auto length = static_cast<std::size_t>(terminator - bytes.begin());
  cursor_ += static_cast<std::uint32_t>(length);
  if (terminator == bytes.end()) {
    failed_ = true;
  } else {
    ++cursor_;
  }
  return {reinterpret_cast<const char*>(bytes.data()), length};
}

std::span<const std::byte> PacketReader::read_bytes(std::size_t count) noexcept {
  const auto current = align();
  if (current > bytes_.size() || count > remaining() ||
      count > std::numeric_limits<std::uint32_t>::max() - current) {
    failed_ = true;
    return {};
  }
  cursor_ = current + static_cast<std::uint32_t>(count);
  return bytes_.subspan(current, count);
}

TypeRarity PacketReader::read_type_rarity(std::uint8_t maximum_type) noexcept {
  const auto encoded = variable32(true);
  if (!encoded.present) return {};

  const auto type = static_cast<std::uint8_t>(encoded.value);
  const auto rarity = static_cast<std::uint8_t>(type ? read_byte() : 0);
  if (!type || type > maximum_type || rarity >= 10) return {};
  return {type, rarity};
}

TypeRarity PacketReader::read_petal_pair() noexcept {
  return read_type_rarity(118);
}

TypeRarity PacketReader::read_mob_pair() noexcept {
  return read_type_rarity(84);
}

bool PacketReader::read_length_prefixed_bool() noexcept {
  const auto requested = variable32().value;
  const auto remaining = cursor_ <= bytes_.size()
                             ? static_cast<std::uint32_t>(bytes_.size()) - cursor_
                             : 0u;
  const auto count = remaining < requested ? remaining : requested;
  if (count < requested) failed_ = true;
  const auto value = count ? (byte_at(cursor_) & 1u) != 0 : false;
  cursor_ += count;
  return value;
}

}  // namespace florr::client::net

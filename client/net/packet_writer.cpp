#include "packet_writer.hpp"

#include <array>
#include <cstring>
#include <limits>

namespace florr::client::net {

PacketWriter::PacketWriter(std::span<std::byte> bytes, std::size_t size) noexcept
    : bytes_(bytes), size_(size <= bytes.size() ? size : 0), failed_(size > bytes.size()) {}

std::size_t PacketWriter::encode_varuint32(
    std::uint32_t value, std::span<std::byte> destination) noexcept {
  std::size_t count = 0;
  do {
    const auto payload = static_cast<std::uint8_t>(value & 0x7fu);
    value >>= 7;
    const auto encoded = static_cast<std::uint8_t>(payload | (value ? 0x80u : 0u));
    destination[count++] = static_cast<std::byte>(encoded);
  } while (value);
  return count;
}

bool PacketWriter::append(std::span<const std::byte> source) noexcept {
  if (failed_) return false;
  if (source.size() > remaining()) {
    failed_ = true;
    return false;
  }
  if (!source.empty()) {
    std::memmove(bytes_.data() + size_, source.data(), source.size());
  }
  size_ += source.size();
  return true;
}

bool PacketWriter::write_byte(std::uint8_t value) noexcept {
  const auto encoded = static_cast<std::byte>(value);
  return append(std::span<const std::byte>(&encoded, 1));
}

bool PacketWriter::write_varuint32(std::uint32_t value) noexcept {
  std::array<std::byte, 5> encoded{};
  const auto count = encode_varuint32(value, encoded);
  return append(std::span<const std::byte>(encoded).first(count));
}

bool PacketWriter::write_cstring(std::string_view value) noexcept {
  if (failed_) return false;

  auto length = value.find('\0');
  if (length == std::string_view::npos) length = value.size();
  if (length == std::numeric_limits<std::size_t>::max()) {
    failed_ = true;
    return false;
  }

  const auto needed = length + 1;
  if (needed > remaining()) {
    failed_ = true;
    return false;
  }
  if (length) {
    std::memmove(bytes_.data() + size_, value.data(), length);
  }
  bytes_[size_ + length] = std::byte{};
  size_ += needed;
  return true;
}

bool PacketWriter::write_type_rarity(TypeRarity value) noexcept {
  std::array<std::byte, 6> encoded{};
  const auto count = encode_varuint32(value.type, encoded);
  const auto total = count + (value.type ? 1u : 0u);
  if (value.type) encoded[count] = static_cast<std::byte>(value.rarity);
  return append(std::span<const std::byte>(encoded).first(total));
}

std::span<const std::byte> PacketWriter::bytes() const noexcept {
  return std::span<const std::byte>(bytes_).first(size_);
}

std::size_t PacketWriter::remaining() const noexcept {
  return bytes_.size() - size_;
}

void PacketWriter::reset(std::size_t size) noexcept {
  if (size > bytes_.size()) {
    size_ = 0;
    failed_ = true;
    return;
  }
  size_ = size;
  failed_ = false;
}

}  // namespace florr::client::net

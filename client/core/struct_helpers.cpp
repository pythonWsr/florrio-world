#include "core/struct_helpers.hpp"

namespace florr::client::core {
namespace {

template <std::size_t Width>
std::uint32_t read_unsigned_le(std::span<const std::byte> bytes) noexcept {
  static_assert(Width >= 1 && Width <= 4);
  if (bytes.size() < Width) __builtin_trap();
  std::uint32_t value = 0;
  for (std::size_t index = 0; index < Width; ++index) {
    value |= static_cast<std::uint32_t>(
                 std::to_integer<std::uint8_t>(bytes[index]))
             << (index * 8);
  }
  return value;
}

}  // namespace

std::uint16_t read_u16_le(std::span<const std::byte> bytes) noexcept {
  return static_cast<std::uint16_t>(read_unsigned_le<2>(bytes));
}

std::uint32_t read_u24_le(std::span<const std::byte> bytes) noexcept {
  return read_unsigned_le<3>(bytes);
}

std::uint32_t read_u32_le(std::span<const std::byte> bytes) noexcept {
  return read_unsigned_le<4>(bytes);
}

std::uint16_t read_u16_le(std::span<const std::uint8_t> bytes) noexcept {
  return read_u16_le(std::as_bytes(bytes));
}

std::uint32_t read_u24_le(std::span<const std::uint8_t> bytes) noexcept {
  return read_u24_le(std::as_bytes(bytes));
}

std::uint32_t read_u32_le(std::span<const std::uint8_t> bytes) noexcept {
  return read_u32_le(std::as_bytes(bytes));
}

const WordPair& indexed_record_value(
    std::span<const IndexedValueRecord> records, std::size_t index) noexcept {
  if (index >= records.size()) __builtin_trap();
  return records[index].value;
}

bool greater_than_point_9999(float value) noexcept {
  return static_cast<double>(value) > 0x1.fff2e48e8a71ep-1;
}

}  // namespace florr::client::core

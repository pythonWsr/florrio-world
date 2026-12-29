#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace florr::client::net {

struct TypeRarity {
  std::uint8_t type{};
  std::uint8_t rarity{};
};

// Value-oriented reader for the client's wire packet primitives. The reader
// owns only cursor state; the bytes remain in the caller-provided span.
class PacketReader {
 public:
  explicit PacketReader(std::span<const std::byte> bytes,
                        std::uint32_t cursor = 0,
                        std::uint32_t bit_cursor = 0) noexcept
      : bytes_(bytes),
        cursor_(cursor),
        bit_cursor_(bit_cursor),
        failed_(cursor > bytes.size() || bit_cursor > 7 ||
                (bit_cursor && cursor >= bytes.size())) {}

  std::uint32_t read_varuint32() noexcept;
  std::uint32_t read_sparse_delta() noexcept;
  std::int32_t read_varint32() noexcept;
  std::uint64_t read_varuint64() noexcept;
  std::int64_t read_varint64() noexcept;

  std::uint8_t read_byte() noexcept;
  std::uint32_t read_bit() noexcept;
  std::uint16_t read_fixed_u16() noexcept;
  std::uint32_t read_fixed_u32() noexcept;
  std::uint32_t read_entity_handle() noexcept;
  float read_finite_float32() noexcept;
  double read_float64() noexcept;
  // The bound includes the terminator. Returned text borrows the packet bytes.
  std::string_view read_cstring(
      std::size_t maximum_bytes = std::numeric_limits<std::size_t>::max()) noexcept;
  std::span<const std::byte> read_bytes(std::size_t count) noexcept;

  TypeRarity read_petal_pair() noexcept;
  TypeRarity read_mob_pair() noexcept;
  bool read_length_prefixed_bool() noexcept;

  [[nodiscard]] std::uint32_t cursor() const noexcept { return cursor_; }
  [[nodiscard]] std::uint32_t bit_cursor() const noexcept { return bit_cursor_; }
  [[nodiscard]] std::size_t remaining() const noexcept;
  [[nodiscard]] bool failed() const noexcept { return failed_; }

 private:
  struct Variable32 {
    std::uint32_t value{};
    bool present{};
  };

  [[nodiscard]] std::uint32_t align() noexcept;
  [[nodiscard]] bool take(std::uint8_t& value) noexcept;
  [[nodiscard]] Variable32 variable32(bool low_byte_only = false) noexcept;
  [[nodiscard]] TypeRarity read_type_rarity(std::uint8_t maximum_type) noexcept;
  [[nodiscard]] std::uint8_t byte_at(std::uint32_t index) const noexcept;

  std::span<const std::byte> bytes_;
  std::uint32_t cursor_{};
  std::uint32_t bit_cursor_{};
  bool failed_{};
};

}  // namespace florr::client::net

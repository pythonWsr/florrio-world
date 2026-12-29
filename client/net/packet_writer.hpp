#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "packet_reader.hpp"

namespace florr::client::net {

// Value-oriented writer for the client's wire packet primitives. The writer
// borrows the caller-provided storage and never allocates.
class PacketWriter {
 public:
  explicit PacketWriter(std::span<std::byte> bytes,
                        std::size_t size = 0) noexcept;

  bool write_byte(std::uint8_t value) noexcept;
  bool write_varuint32(std::uint32_t value) noexcept;
  bool write_cstring(std::string_view value) noexcept;
  bool write_type_rarity(TypeRarity value) noexcept;
  bool write_bytes(std::span<const std::byte> bytes) noexcept {
    return append(bytes);
  }

  [[nodiscard]] std::span<const std::byte> bytes() const noexcept;
  [[nodiscard]] std::size_t size() const noexcept { return size_; }
  [[nodiscard]] std::size_t remaining() const noexcept;
  [[nodiscard]] bool failed() const noexcept { return failed_; }

  void reset(std::size_t size = 0) noexcept;

 private:
  static std::size_t encode_varuint32(std::uint32_t value,
                                      std::span<std::byte> destination) noexcept;
  bool append(std::span<const std::byte> source) noexcept;

  std::span<std::byte> bytes_;
  std::size_t size_{};
  bool failed_{};
};

}  // namespace florr::client::net

#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::net {

// Native reader fields: data +0, length +4, byte cursor +8, bit cursor +12.
class PacketReader {
 public:
  PacketReader(core::LinearMemory memory, std::uint32_t address) noexcept
      : memory_(memory), address_(address) {}

  std::uint32_t read_varuint32() const noexcept;
  std::int32_t read_varint32() const noexcept;
  std::uint64_t read_varuint64() const noexcept;
  std::int64_t read_varint64() const noexcept;

  std::uint8_t read_byte() const noexcept;
  std::uint32_t read_bit() const noexcept;
  std::uint32_t read_fixed_u32() const noexcept;
  std::uint32_t read_entity_handle() const noexcept;
  float read_finite_float32() const noexcept;

  void read_petal_pair(std::uint32_t destination) const noexcept;
  void read_mob_pair(std::uint32_t destination) const noexcept;
  void read_length_prefixed_bool(std::uint32_t destination) const noexcept;

 private:
  struct Input {
    std::uint32_t data;
    std::uint32_t length;
    std::uint32_t cursor;
  };

  struct Variable32 {
    std::uint32_t value;
    bool present;
  };

  std::uint32_t align() const noexcept;
  Input begin_variable() const noexcept;
  bool take(Input& input, std::uint8_t& value) const noexcept;
  Variable32 variable32(Input& input, bool low_byte_only = false) const noexcept;
  void read_type_rarity(std::uint32_t destination, std::uint8_t maximum_type) const noexcept;

  core::LinearMemory memory_;
  std::uint32_t address_;
};

}  // namespace florr::client::net

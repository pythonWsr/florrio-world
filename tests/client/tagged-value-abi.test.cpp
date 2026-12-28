#include "host/tagged_value_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

using florr::client::core::LinearMemory;
using Writer = void (*)(LinearMemory, std::uint32_t, std::uint32_t,
                       std::uint32_t) noexcept;

template <class T>
void check_integer_writer(Writer writer, T input, std::int64_t expected) {
  std::array<std::byte, 96> bytes;
  bytes.fill(std::byte{0xa5});
  const LinearMemory memory(bytes);
  memory.store<T>(3, 0, input);
  writer(memory, 49, 0x12345678, 3);
  assert(memory.load<std::uint32_t>(49) == 6);
  assert(memory.load<std::int64_t>(49, 8) == expected);
  for (const auto index : {48u, 53u, 54u, 55u, 56u, 65u}) {
    assert(bytes[index] == std::byte{0xa5});
  }
}

void integer_abi_reads_only_the_declared_source_width() {
  using namespace florr::client::core;
  check_integer_writer(write_u32_value, std::uint32_t{0xffffffffu}, 4294967295ll);
  check_integer_writer(write_u16_value, std::uint16_t{0xffffu}, 65535);
  check_integer_writer(write_u8_value, std::uint8_t{0xffu}, 255);
  check_integer_writer(write_i32_value,
                       std::numeric_limits<std::int32_t>::min(), -2147483648ll);
  check_integer_writer(write_i16_value, std::int16_t{-32768}, -32768);
  check_integer_writer(write_i8_value, std::int8_t{-128}, -128);
}

void byte_abi_preserves_the_other_payload_bytes() {
  std::array<std::byte, 96> bytes;
  bytes.fill(std::byte{0xa5});
  const LinearMemory memory(bytes);
  memory.store<std::uint8_t>(3, 0, 7);
  florr::client::core::write_byte_value(memory, 49, 999, 3);
  assert(memory.load<std::uint32_t>(49) == 1);
  assert(memory.load<std::uint8_t>(49, 8) == 7);
  for (std::uint32_t index = 58; index < 65; ++index) {
    assert(bytes[index] == std::byte{0xa5});
  }
}

void source_alias_is_read_before_destination_is_overwritten() {
  std::array<std::byte, 64> bytes{};
  const LinearMemory memory(bytes);
  memory.store<std::int32_t>(16, 0, -3);
  florr::client::core::write_i32_value(memory, 16, 0, 16);
  assert(memory.load<std::uint32_t>(16) == 6);
  assert(memory.load<std::int64_t>(16, 8) == -3);
  memory.store<std::uint8_t>(16, 0, 0xfe);
  florr::client::core::write_byte_value(memory, 16, 0, 16);
  assert(memory.load<std::uint32_t>(16) == 1);
  assert(memory.load<std::uint8_t>(16, 8) == 0xfe);
}

}  // namespace

int main() {
  integer_abi_reads_only_the_declared_source_width();
  byte_abi_preserves_the_other_payload_bytes();
  source_alias_is_read_before_destination_is_overwritten();
}

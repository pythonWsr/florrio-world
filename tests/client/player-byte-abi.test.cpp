#include "host/player_byte_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

using florr::client::core::LinearMemory;
namespace host = florr::client::host;

void reader_record(LinearMemory memory, std::uint32_t address, std::uint32_t data,
                   std::uint32_t length, std::uint32_t cursor = 0,
                   std::uint32_t bit_cursor = 0) {
  memory.store<std::uint32_t>(address, 0, data);
  memory.store<std::uint32_t>(address, 4, length);
  memory.store<std::uint32_t>(address, 8, cursor);
  memory.store<std::uint32_t>(address, 12, bit_cursor);
}

void prefix_boundary() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  constexpr std::uint32_t reader = 16, data = 64, component = 128;
  LinearMemory memory(bytes);
  reader_record(memory, reader, data, 6);
  const std::array packet{std::byte{0x81}, std::byte{1}, std::byte{7},
                          std::byte{31}, std::byte{42}, std::byte{99}};
  for (std::size_t index = 0; index < packet.size(); ++index) {
    bytes[data + index] = packet[index];
  }
  auto expected = bytes;
  LinearMemory output(expected);
  output.store<std::uint16_t>(component, 12, 129);
  output.store<std::uint8_t>(component, 14, 7);
  output.store<std::uint8_t>(component, 15, 31);
  output.store<std::uint8_t>(component, 16, 42);
  output.store<std::uint32_t>(component, 20, 99);
  output.store<std::uint32_t>(reader, 8, packet.size());
  host::decode_player_byte_prefix(memory, reader, component);
  assert(bytes == expected);
}

void sparse_preserves_bytes() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  constexpr std::uint32_t reader = 16, data = 64, component = 128;
  LinearMemory memory(bytes);
  reader_record(memory, reader, data, 4);
  bytes[data] = std::byte{7};
  bytes[data + 1] = std::byte{91};
  bytes[data + 2] = std::byte{2};
  bytes[data + 3] = std::byte{0xfe};
  auto expected = bytes;
  LinearMemory output(expected);
  output.store<std::uint8_t>(component, 15, 91);
  output.store<std::uint32_t>(reader, 8, 3);
  assert(host::decode_player_byte_sparse(memory, reader, component) == 9);
  assert(bytes == expected);

  bytes[data] = std::byte{1};
  reader_record(memory, reader, data, 1);
  expected = bytes;
  LinearMemory(expected).store<std::uint32_t>(reader, 8, 1);
  assert(host::decode_player_byte_sparse(memory, reader, 0xfffffff0u) == 0);
  assert(bytes == expected);
}

void truncation_and_alignment() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  constexpr std::uint32_t reader = 16, data = 64, component = 128;
  LinearMemory memory(bytes);
  reader_record(memory, reader, data, 2, 0, 3);
  bytes[data] = std::byte{0xfe};
  bytes[data + 1] = std::byte{0x81};
  auto expected = bytes;
  LinearMemory output(expected);
  output.store<std::uint16_t>(component, 12, 1);
  output.store<std::uint8_t>(component, 14, 0);
  output.store<std::uint8_t>(component, 15, 0);
  output.store<std::uint8_t>(component, 16, 0);
  output.store<std::uint32_t>(component, 20, 0);
  output.store<std::uint32_t>(reader, 8, 2);
  output.store<std::uint32_t>(reader, 12, 0);
  host::decode_player_byte_prefix(memory, reader, component);
  assert(bytes == expected);

  reader_record(memory, reader, data, 3);
  bytes[data] = std::byte{0x81};
  bytes[data + 1] = std::byte{0x82};
  bytes[data + 2] = std::byte{0x83};
  assert(host::read_player_byte_variable(memory, reader) == 49409);
  assert(memory.load<std::uint32_t>(reader, 8) == 3);
}

void aliased_packet_writes() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  constexpr std::uint32_t reader = 16, component = 64, data = component + 12;
  LinearMemory memory(bytes);
  reader_record(memory, reader, data, 7);
  const std::array packet{std::byte{0x81}, std::byte{2},  std::byte{7},
                          std::byte{55},   std::byte{88}, std::byte{99},
                          std::byte{1}};
  for (std::size_t index = 0; index < packet.size(); ++index) {
    bytes[data + index] = packet[index];
  }
  host::decode_player_byte_prefix(memory, reader, component);
  assert(memory.load<std::uint16_t>(component, 12) == 257);
  assert(memory.load<std::uint8_t>(component, 14) == 7);
  assert(memory.load<std::uint8_t>(component, 15) == 55);
  assert(memory.load<std::uint8_t>(component, 16) == 88);
  assert(memory.load<std::uint32_t>(component, 20) == 99);
  assert(memory.load<std::uint32_t>(reader, 8) == 6);

  bytes.fill(std::byte{0xa5});
  reader_record(memory, reader, component + 11, 6);
  memory.store<std::uint8_t>(component, 11, 42);
  memory.store<std::uint8_t>(component, 12, 99);
  memory.store<std::uint8_t>(component, 13, 77);
  memory.store<std::uint8_t>(component, 14, 66);
  memory.store<std::uint8_t>(component, 15, 55);
  memory.store<std::uint8_t>(component, 16, 44);
  host::decode_player_byte_prefix(memory, reader, component);
  assert(memory.load<std::uint16_t>(component, 12) == 42);
  assert(memory.load<std::uint8_t>(component, 14) == 42);
  assert(memory.load<std::uint8_t>(component, 15) == 0);
  assert(memory.load<std::uint8_t>(component, 16) == 42);
  assert(memory.load<std::uint32_t>(component, 20) == 0);
  assert(memory.load<std::uint32_t>(reader, 8) == 5);
}

void reset_boundary() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  constexpr std::uint32_t component = 128;
  LinearMemory memory(bytes);
  auto expected = bytes;
  LinearMemory output(expected);
  output.store<std::uint32_t>(component, 12, 1);
  output.store<std::uint8_t>(component, 16, 0);
  output.store<std::uint32_t>(component, 20, 0);
  host::reset_player_byte_fields(memory, component);
  assert(bytes == expected);
  host::reset_player_byte_fields(memory, component);
  assert(bytes == expected);
}

}  // namespace

int main() {
  prefix_boundary();
  sparse_preserves_bytes();
  truncation_and_alignment();
  aliased_packet_writes();
  reset_boundary();
}

#include "host/enum_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::EnumTable;
using florr::client::core::LinearMemory;
namespace host = florr::client::host;

namespace {

void abi_reads_tables_without_mutating_memory() {
  std::array<std::byte, 2048> bytes;
  bytes.fill(std::byte{0xa5});
  LinearMemory memory(bytes);
  constexpr host::EnumConversionTableAddresses addresses{64, 1024};
  for (std::uint32_t index = 0; index < 128; ++index) {
    const auto lowered = index >= static_cast<std::uint32_t>('A') &&
                                 index <= static_cast<std::uint32_t>('Z')
                             ? index + 32u
                             : index;
    memory.store<std::int32_t>(addresses.ascii_lower, index * 4u,
                               static_cast<std::int32_t>(lowered));
    const auto upper = index >= static_cast<std::uint32_t>('a') &&
                               index <= static_cast<std::uint32_t>('z')
                           ? index - 32u
                           : index;
    memory.store<std::int32_t>(addresses.ascii_upper, index * 4u,
                               static_cast<std::int32_t>(upper));
  }
  const auto before = bytes;
  const auto tables = host::read_enum_conversion_tables(memory, addresses);
  assert(tables.value(EnumTable::ascii_lower, 0x41) == 0x61);
  assert(tables.value(EnumTable::ascii_upper, 0x61) == 0x41);
  assert(host::enum_sign_extend(memory, addresses, EnumTable::ascii_lower,
                                0x41) == 0x61);
  assert(host::enum_sign_extend(memory, addresses, EnumTable::ascii_upper, 0x80) ==
         -128);
  assert(host::enum_map_or_value(memory, addresses, EnumTable::ascii_lower,
                                 0x80) == 0x80);
  assert(host::enum_map_or_value(memory, addresses, EnumTable::ascii_upper,
                                 0x7a) == 0x5a);
  assert(bytes == before);
}

}  // namespace

int main() {
  abi_reads_tables_without_mutating_memory();
}

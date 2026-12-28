#include "host/enum_abi.hpp"

#include <cstddef>

namespace florr::client::host {
namespace {

constexpr std::size_t kEnumTableSize = 128;

void read_table(core::LinearMemory memory, std::uint32_t address,
                std::array<std::int32_t, kEnumTableSize>& destination) noexcept {
  for (std::size_t index = 0; index < destination.size(); ++index) {
    destination[index] = memory.load<std::int32_t>(
        address, static_cast<std::uint32_t>(index * sizeof(std::int32_t)));
  }
}

}  // namespace

core::EnumConversionTables read_enum_conversion_tables(
    core::LinearMemory memory,
    EnumConversionTableAddresses addresses) noexcept {
  core::EnumConversionTables tables{};
  read_table(memory, addresses.ascii_lower, tables.ascii_lower);
  read_table(memory, addresses.ascii_upper, tables.ascii_upper);
  return tables;
}

std::int32_t enum_sign_extend(core::LinearMemory memory,
                              EnumConversionTableAddresses addresses,
                              core::EnumTable table,
                              std::int32_t value) noexcept {
  return read_enum_conversion_tables(memory, addresses).sign_extend(table, value);
}

std::int32_t enum_map_or_value(core::LinearMemory memory,
                               EnumConversionTableAddresses addresses,
                               core::EnumTable table,
                               std::int32_t value) noexcept {
  return read_enum_conversion_tables(memory, addresses).map_or_value(table, value);
}

std::int32_t normalize_enum_five(core::LinearMemory memory,
                                 std::uint32_t address) noexcept {
  return core::normalize_enum_five(memory.load<std::uint8_t>(address, 5));
}

std::int32_t normalize_enum_six(core::LinearMemory memory,
                                std::uint32_t address) noexcept {
  return core::normalize_enum_six(memory.load<std::uint8_t>(address, 5));
}

std::int32_t table_a_sign_extend(core::LinearMemory, std::uint32_t,
                                 std::int32_t value) noexcept {
  return core::table_a_sign_extend(value);
}

std::int32_t table_b_sign_extend(core::LinearMemory, std::uint32_t,
                                 std::int32_t value) noexcept {
  return core::table_b_sign_extend(value);
}

std::int32_t table_a_or_value(core::LinearMemory, std::uint32_t,
                              std::int32_t value) noexcept {
  return core::table_a_or_value(value);
}

std::int32_t table_b_or_value(core::LinearMemory, std::uint32_t,
                              std::int32_t value) noexcept {
  return core::table_b_or_value(value);
}

}  // namespace florr::client::host

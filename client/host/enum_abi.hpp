#pragma once

#include "core/enum_helpers.hpp"
#include "core/enum_tables.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

struct EnumConversionTableAddresses {
  std::uint32_t ascii_lower;
  std::uint32_t ascii_upper;
};

core::EnumConversionTables read_enum_conversion_tables(
    core::LinearMemory memory,
    EnumConversionTableAddresses addresses) noexcept;

std::int32_t enum_sign_extend(core::LinearMemory memory,
                              EnumConversionTableAddresses addresses,
                              core::EnumTable table,
                              std::int32_t value) noexcept;
std::int32_t enum_map_or_value(core::LinearMemory memory,
                               EnumConversionTableAddresses addresses,
                               core::EnumTable table,
                               std::int32_t value) noexcept;

// Legacy Wasm-shaped enum helpers. Address and field decoding stay in this
// adapter; semantic callers use the typed functions in core/enum_helpers.hpp.
std::int32_t normalize_enum_five(core::LinearMemory memory,
                                 std::uint32_t address) noexcept;
std::int32_t normalize_enum_six(core::LinearMemory memory,
                                std::uint32_t address) noexcept;
std::int32_t table_a_sign_extend(core::LinearMemory memory,
                                 std::uint32_t ignored,
                                 std::int32_t value) noexcept;
std::int32_t table_b_sign_extend(core::LinearMemory memory,
                                 std::uint32_t ignored,
                                 std::int32_t value) noexcept;
std::int32_t table_a_or_value(core::LinearMemory memory, std::uint32_t ignored,
                              std::int32_t value) noexcept;
std::int32_t table_b_or_value(core::LinearMemory memory, std::uint32_t ignored,
                              std::int32_t value) noexcept;

}  // namespace florr::client::host

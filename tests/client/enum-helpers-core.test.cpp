#include "core/enum_helpers.hpp"
#include "core/enum_tables.hpp"
#include "host/enum_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::EnumTable;
using florr::client::core::EnumConversionTables;
using florr::client::core::kEnumConversionTables;
using florr::client::core::table_a_or_value;
using florr::client::core::table_a_sign_extend;
using florr::client::core::table_b_or_value;
using florr::client::core::table_b_sign_extend;
using florr::client::core::clamp_to_signed_byte;

namespace {

void typed_tables_match_static_ascii_semantics() {
  assert(kEnumConversionTables.value(EnumTable::ascii_lower, 0x41) == 0x61);
  assert(kEnumConversionTables.value(EnumTable::ascii_lower, 0x5a) == 0x7a);
  assert(kEnumConversionTables.value(EnumTable::ascii_upper, 0x61) == 0x41);
  assert(kEnumConversionTables.value(EnumTable::ascii_upper, 0x7a) == 0x5a);
  assert(kEnumConversionTables.sign_extend(EnumTable::ascii_lower, 0x7f) ==
         0x7f);
  assert(kEnumConversionTables.sign_extend(EnumTable::ascii_lower, -1) == -1);
  assert(kEnumConversionTables.sign_extend(EnumTable::ascii_upper, 0x80) ==
         -128);
  assert(kEnumConversionTables.map_or_value(EnumTable::ascii_lower, 0x41) ==
         0x61);
  assert(kEnumConversionTables.map_or_value(EnumTable::ascii_lower, 0x80) ==
         0x80);
  assert(kEnumConversionTables.map_or_value(EnumTable::ascii_upper, 0x61) ==
         0x41);
  assert(EnumConversionTables::sign_extend_byte(0x61) == 0x61);
}

void legacy_symbols_use_typed_tables() {
  assert(table_a_sign_extend(0x41) == 0x61);
  assert(table_b_sign_extend(0x61) == 0x41);
  assert(table_a_or_value(0x5a) == 0x7a);
  assert(table_b_or_value(0x7a) == 0x5a);
  assert(clamp_to_signed_byte(0, 0x7a, 0x61) == 0x7a);
}

}  // namespace

int main() {
  typed_tables_match_static_ascii_semantics();
  legacy_symbols_use_typed_tables();
}

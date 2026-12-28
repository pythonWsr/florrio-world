#include "core/enum_helpers.hpp"

#include "core/enum_tables.hpp"

namespace florr::client::core {

std::int32_t normalize_enum_five(std::uint8_t value) noexcept {
  return value > 5 ? 5 : (value == 5 ? 3 : 1);
}

std::int32_t normalize_enum_six(std::uint8_t value) noexcept {
  return value > 6 ? 3 : (value == 6 ? 2 : 1);
}

std::int32_t select_negative_or_zero(std::uint32_t, std::int32_t value,
                                     std::uint32_t) noexcept {
  return value < 0 ? value : 0;
}

std::int32_t table_a_sign_extend(std::int32_t value) noexcept {
  return kEnumConversionTables.sign_extend(EnumTable::ascii_lower, value);
}

std::int32_t table_b_sign_extend(std::int32_t value) noexcept {
  return kEnumConversionTables.sign_extend(EnumTable::ascii_upper, value);
}

std::int32_t clamp_to_signed_byte(std::uint32_t, std::int32_t value,
                                  std::int32_t fallback) noexcept {
  const auto selected = static_cast<std::uint32_t>(value) < 128u
                            ? value
                            : fallback;
  return EnumConversionTables::sign_extend_byte(selected);
}

std::int32_t table_a_or_value(std::int32_t value) noexcept {
  return kEnumConversionTables.map_or_value(EnumTable::ascii_lower, value);
}

std::int32_t table_b_or_value(std::int32_t value) noexcept {
  return kEnumConversionTables.map_or_value(EnumTable::ascii_upper, value);
}

}  // namespace florr::client::core

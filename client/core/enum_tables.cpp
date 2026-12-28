#include "core/enum_tables.hpp"

namespace florr::client::core {
namespace {

std::int32_t sign_extend_low_byte(std::uint32_t value) noexcept {
  return static_cast<std::int32_t>(
      static_cast<std::int8_t>(static_cast<std::uint8_t>(value)));
}

}  // namespace

std::int32_t EnumConversionTables::value(EnumTable table,
                                         std::uint32_t index) const noexcept {
  if (index < ascii_lower.size()) {
    const auto& selected =
        table == EnumTable::ascii_lower ? ascii_lower : ascii_upper;
    return selected[index];
  }
  // Valid callers pass a signed byte and therefore never need a table entry
  // above 127. Keep malformed input deterministic instead of reading adjacent
  // data from a linear-memory image.
  return static_cast<std::int32_t>(index & 0xffu);
}

std::int32_t EnumConversionTables::sign_extend(
    EnumTable table, std::int32_t value_to_convert) const noexcept {
  if (value_to_convert < 0) return value_to_convert;
  const auto raw =
      value(table, static_cast<std::uint32_t>(value_to_convert) & 0xffu);
  return sign_extend_byte(raw);
}

std::int32_t EnumConversionTables::map_or_value(
    EnumTable table, std::int32_t value_to_convert) const noexcept {
  if (static_cast<std::uint32_t>(value_to_convert) <= 127u) {
    return value(table, static_cast<std::uint32_t>(value_to_convert));
  }
  return value_to_convert;
}

std::int32_t EnumConversionTables::sign_extend_byte(
    std::int32_t value_to_convert) noexcept {
  return sign_extend_low_byte(static_cast<std::uint32_t>(value_to_convert));
}

}  // namespace florr::client::core

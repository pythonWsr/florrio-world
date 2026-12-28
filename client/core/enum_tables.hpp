#pragma once

#include <array>
#include <cstdint>

namespace florr::client::core {

enum class EnumTable : std::uint8_t {
  ascii_lower,
  ascii_upper,
};

struct EnumConversionTables {
  // The client uses these tables to normalize signed-byte values. They are
  // value data, not pointers into the Wasm heap.
  std::array<std::int32_t, 128> ascii_lower{};
  std::array<std::int32_t, 128> ascii_upper{};

  [[nodiscard]] std::int32_t value(EnumTable table,
                                   std::uint32_t index) const noexcept;
  [[nodiscard]] std::int32_t sign_extend(EnumTable table,
                                          std::int32_t value) const noexcept;
  [[nodiscard]] std::int32_t map_or_value(EnumTable table,
                                          std::int32_t value) const noexcept;
  [[nodiscard]] static std::int32_t sign_extend_byte(
      std::int32_t value) noexcept;
};

inline constexpr EnumConversionTables make_enum_conversion_tables() noexcept {
  EnumConversionTables tables{};
  for (std::uint32_t index = 0; index < tables.ascii_upper.size(); ++index) {
    const auto lowered =
        index >= static_cast<std::uint32_t>('A') &&
                index <= static_cast<std::uint32_t>('Z')
            ? index + (static_cast<std::uint32_t>('a') -
                       static_cast<std::uint32_t>('A'))
            : index;
    tables.ascii_lower[index] = static_cast<std::int32_t>(lowered);
    const auto upper =
        index >= static_cast<std::uint32_t>('a') &&
                index <= static_cast<std::uint32_t>('z')
            ? index - (static_cast<std::uint32_t>('a') -
                       static_cast<std::uint32_t>('A'))
            : index;
    tables.ascii_upper[index] = static_cast<std::int32_t>(upper);
  }
  return tables;
}

inline constexpr EnumConversionTables kEnumConversionTables =
    make_enum_conversion_tables();

}  // namespace florr::client::core

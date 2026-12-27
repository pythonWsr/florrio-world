#include "core/enum_helpers.hpp"

namespace florr::client::core {
namespace {

std::int32_t sign_extend_low_byte(std::uint32_t value) noexcept {
  return static_cast<std::int32_t>(
      static_cast<std::int8_t>(static_cast<std::uint8_t>(value)));
}

std::int32_t table_sign_extend(LinearMemory memory, std::uint32_t table,
                               std::int32_t value) noexcept {
  if (value < 0) return value;
  const auto raw = memory.load<std::uint32_t>(
      table + ((static_cast<std::uint32_t>(value) & 255u) << 2));
  return sign_extend_low_byte(raw);
}

std::int32_t table_or_value(LinearMemory memory, std::uint32_t table,
                            std::int32_t value) noexcept {
  if (static_cast<std::uint32_t>(value) <= 127u) {
    return static_cast<std::int32_t>(memory.load<std::uint32_t>(
        table + (static_cast<std::uint32_t>(value) << 2)));
  }
  return value;
}

}  // namespace

std::int32_t normalize_enum_five(LinearMemory memory,
                                 std::uint32_t address) noexcept {
  const auto value = memory.load<std::uint8_t>(address, 5);
  return value > 5 ? 5 : (value == 5 ? 3 : 1);
}

std::int32_t normalize_enum_six(LinearMemory memory,
                                std::uint32_t address) noexcept {
  const auto value = memory.load<std::uint8_t>(address, 5);
  return value > 6 ? 3 : (value == 6 ? 2 : 1);
}

std::int32_t select_negative_or_zero(std::uint32_t, std::int32_t value,
                                     std::uint32_t) noexcept {
  return value < 0 ? value : 0;
}

std::int32_t table_a_sign_extend(LinearMemory memory, std::uint32_t,
                                 std::int32_t value) noexcept {
  return table_sign_extend(memory, kSignedConversionTableA, value);
}

std::int32_t table_b_sign_extend(LinearMemory memory, std::uint32_t,
                                 std::int32_t value) noexcept {
  return table_sign_extend(memory, kSignedConversionTableB, value);
}

std::int32_t clamp_to_signed_byte(std::uint32_t, std::int32_t value,
                                  std::int32_t fallback) noexcept {
  const auto selected =
      static_cast<std::uint32_t>(value) < 128u ? value : fallback;
  return sign_extend_low_byte(static_cast<std::uint32_t>(selected));
}

std::int32_t table_a_or_value(LinearMemory memory, std::uint32_t,
                              std::int32_t value) noexcept {
  return table_or_value(memory, kSignedConversionTableA, value);
}

std::int32_t table_b_or_value(LinearMemory memory, std::uint32_t,
                              std::int32_t value) noexcept {
  return table_or_value(memory, kSignedConversionTableB, value);
}

}  // namespace florr::client::core

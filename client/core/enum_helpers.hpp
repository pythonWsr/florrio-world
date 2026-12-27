#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

inline constexpr std::uint32_t kSignedConversionTableA = 4599168;
inline constexpr std::uint32_t kSignedConversionTableB = 4600704;

std::int32_t normalize_enum_five(LinearMemory memory,
                                 std::uint32_t address) noexcept;  // f2588
std::int32_t normalize_enum_six(LinearMemory memory,
                                std::uint32_t address) noexcept;  // f2670
std::int32_t select_negative_or_zero(std::uint32_t ignored0,
                                     std::int32_t value,
                                     std::uint32_t ignored2) noexcept;  // f2826
std::int32_t table_a_sign_extend(LinearMemory memory, std::uint32_t ignored,
                                 std::int32_t value) noexcept;  // f2829
std::int32_t table_b_sign_extend(LinearMemory memory, std::uint32_t ignored,
                                 std::int32_t value) noexcept;  // f2831
std::int32_t clamp_to_signed_byte(std::uint32_t ignored0, std::int32_t value,
                                  std::int32_t fallback) noexcept;  // f2835
std::int32_t table_a_or_value(LinearMemory memory, std::uint32_t ignored,
                              std::int32_t value) noexcept;  // f2838
std::int32_t table_b_or_value(LinearMemory memory, std::uint32_t ignored,
                              std::int32_t value) noexcept;  // f2840

}  // namespace florr::client::core

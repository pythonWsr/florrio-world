#pragma once

#include "core/linear_memory.hpp"

#include <array>
#include <cstdint>

namespace florr::client::core {

enum class DecimalParseError : std::uint32_t {
  None = 0,
  InvalidArgument = 28,
  ResultOutOfRange = 68,
};

// Native return record: first unparsed character +0, error code +4.
struct DecimalParseResult {
  std::uint32_t end;
  DecimalParseError error;
};
static_assert(sizeof(DecimalParseResult) == 8);

// Original data at 4610128; the first word is zero-filled rather than one.
inline constexpr std::uint32_t kDecimalLeadingScaleAddress = 4610128;
inline constexpr std::array<std::uint32_t, 10> kDecimalLeadingScales{
    0, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000};

// f596: parse [first,last), writing the i32 bit pattern only on success.
// stack_pointer is WASM global 0; its 48-byte scratch frame does not update that global.
void parse_signed_decimal32(LinearMemory memory, std::uint32_t result,
                            std::uint32_t first, std::uint32_t last,
                            std::uint32_t value, std::uint32_t stack_pointer) noexcept;

}  // namespace florr::client::core

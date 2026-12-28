#pragma once

#include "core/decimal_parser.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// Native return record: first unparsed character +0, error code +4.
struct DecimalParseResult {
  std::uint32_t end;
  DecimalParseError error;
};
static_assert(sizeof(DecimalParseResult) == 8);

// f596 compatibility boundary. The typed core does not expose a scratch
// frame or linear-memory layout.
void parse_signed_decimal32(LinearMemory memory, std::uint32_t result,
                            std::uint32_t first, std::uint32_t last,
                            std::uint32_t value,
                            std::uint32_t stack_pointer) noexcept;

}  // namespace florr::client::core

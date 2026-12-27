#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// f1533 consumes the two 64-bit words produced by the decimal accumulator and
// rounds that extended value to an IEEE-754 binary64 bit pattern.
double round_extended_to_double(std::uint64_t low, std::uint64_t high) noexcept;

// f667/f1332: parse a number beginning at address. When end_output is non-zero,
// write the first unconsumed byte address there, as the original parser does.
double parse_number(LinearMemory memory, std::uint32_t address,
                    std::uint32_t end_output = 0) noexcept;

// f460: parse a number without requesting the end pointer.
double parse_number_at(LinearMemory memory, std::uint32_t address) noexcept;

}  // namespace florr::client::core

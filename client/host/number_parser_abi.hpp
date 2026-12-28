#pragma once

#include "host/linear_memory.hpp"
#include "core/number_parser.hpp"

#include <cstdint>

namespace florr::client::core {

// f1533 compatibility boundary. The raw pair is assembled into the native
// Emscripten binary128 representation only in the host adapter.
double round_extended_to_double(std::uint64_t low, std::uint64_t high) noexcept;

// f667/f1332 compatibility boundary. `end_output`, when non-zero, receives the
// first unconsumed linear-memory address.
double parse_number(LinearMemory memory, std::uint32_t address,
                    std::uint32_t end_output = 0) noexcept;

// f460 compatibility boundary without an end-pointer output.
double parse_number_at(LinearMemory memory, std::uint32_t address) noexcept;

}  // namespace florr::client::core

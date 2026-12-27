#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// f388: take one representable step toward the second argument.
double next_after(double value, double toward) noexcept;

// f392: exp(value) - 1, retaining the small-argument correction.
double exponential_minus_one(double value) noexcept;

// f543: the original table-driven natural logarithm. Constants occupy
// 1024..5263; stack_pointer is the current WASM global 0, not a new frame.
double natural_logarithm(LinearMemory memory, std::uint32_t stack_pointer,
                         double value) noexcept;

}  // namespace florr::client::core

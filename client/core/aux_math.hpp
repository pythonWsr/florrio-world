#pragma once

#include <cstdint>

namespace florr::client::core {

// f924, called by f410. Evaluate the original polynomial and select its
// reciprocal branch before demoting the result to f32.
float kernel_f924(double value, std::uint32_t reciprocal) noexcept;

// f1335, called by f1909. Evaluate the original paired Horner polynomials.
double kernel_f1335(double value) noexcept;

}  // namespace florr::client::core

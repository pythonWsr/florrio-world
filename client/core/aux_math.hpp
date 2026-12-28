#pragma once

#include <cstdint>

namespace florr::client::core {

// Legacy compatibility wrappers for callers that need a tangent value or its
// reciprocal. The implementation delegates to the standard math runtime.
float kernel_f924(double value, std::uint32_t reciprocal) noexcept;

// Legacy compatibility wrapper for the asin polynomial correction. The input
// is z = x*x and the result is correction(z) = asin(sqrt(z))/sqrt(z) - 1,
// with the zero limit defined as 0; callers supply z in the domain [0, 1].
double kernel_f1335(double value) noexcept;

}  // namespace florr::client::core

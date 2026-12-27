#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

enum class IntegerParity : std::uint32_t {
  non_integer = 0,
  odd = 1,
  even = 2,
};

// f2447: classify an exponent by its binary64 representation.
IntegerParity classify_integer_exponent(std::uint64_t bits) noexcept;

// f481: original table-driven power. Data at 7784..9943 supplies exponential
// reconstruction; 9944..14111 supplies the logarithm approximation.
double table_power(LinearMemory memory, std::uint32_t& stack_pointer,
                   double base, double exponent) noexcept;

}  // namespace florr::client::core

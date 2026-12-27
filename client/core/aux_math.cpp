#include "core/aux_math.hpp"

namespace florr::client::core {

float kernel_f924(double value, std::uint32_t reciprocal) noexcept {
  const double square = value * value;
  const double cube = square * value;
  const double fourth = square * square;
  const double seventh = fourth * cube;

  const double seventh_factor =
      fourth * (square * 0x1.362b9bf971bcdp-7 +
                0x1.85dadfcecf44ep-9) +
      (square * 0x1.91df3908c33cep-6 + 0x1.b54c91d865afep-5);
  const double cubic_factor =
      square * (square * 0x1.112fd38999f72p-3 +
                0x1.5554d3418c99fp-2);
  const double denominator =
      seventh * seventh_factor + (cube * cubic_factor + value);
  // f64.div is executed before the WASM select, even when reciprocal is zero.
  const double reciprocal_value = -1.0 / denominator;
  const double selected = reciprocal ? reciprocal_value : denominator;
  return static_cast<float>(selected);
}

double kernel_f1335(double value) noexcept {
  const double numerator_inner =
      value * (value * (value * (value * 0x1.23de10dfdf709p-15 +
                               0x1.9efe07501b288p-11) +
                       -0x1.48228b5688f3bp-5) +
               0x1.9c1550e884455p-3) +
      -0x1.4d61203eb6f7dp-2;
  const double numerator =
      value * (value * numerator_inner + 0x1.5555555555555p-3);

  const double denominator_inner =
      value * (value * (value * (value * 0x1.3b8c5b12e9282p-4 +
                               -0x1.6066c1b8d0159p-1) +
                       0x1.02ae59c598ac8p+1) +
               -0x1.33a271c8a2d4bp+1) +
      1.0;
  return numerator / denominator_inner;
}

}  // namespace florr::client::core

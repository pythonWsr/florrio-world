#include "core/aux_math.hpp"
#include "core/elementary_math.hpp"
#include "core/logarithm_data.hpp"
#include "core/power.hpp"
#include "core/trigonometry.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

namespace {

using namespace florr::client::core;

void expect_near(double actual, double expected, double tolerance) {
  assert(std::isfinite(actual));
  assert(std::abs(actual - expected) <= tolerance);
}

void elementary_operations() {
  constexpr auto infinity = std::numeric_limits<double>::infinity();
  constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
  constexpr auto smallest = std::numeric_limits<double>::denorm_min();

  assert(std::bit_cast<std::uint64_t>(next_after(1.0, 2.0)) ==
         std::bit_cast<std::uint64_t>(std::nextafter(1.0, 2.0)));
  assert(std::bit_cast<std::uint64_t>(next_after(-0.0, -1.0)) ==
         std::bit_cast<std::uint64_t>(std::nextafter(-0.0, -1.0)));
  assert(next_after(0.0, 1.0) == smallest);
  assert(next_after(infinity, 0.0) == std::numeric_limits<double>::max());
  assert(std::signbit(next_after(0.0, -0.0)));
  assert(!std::signbit(next_after(-0.0, 0.0)));
  assert(std::isnan(next_after(nan, 1.0)));

  expect_near(exponential_minus_one(1.0e-8), std::expm1(1.0e-8), 1.0e-20);
  assert(exponential_minus_one(smallest) == smallest);
  assert(std::signbit(exponential_minus_one(-0.0)));
  assert(exponential_minus_one(-infinity) == -1.0);
  assert(exponential_minus_one(infinity) == infinity);
  assert(std::isnan(exponential_minus_one(nan)));

  assert(natural_logarithm(1.0) == 0.0);
  assert(std::isinf(natural_logarithm(0.0)) &&
         natural_logarithm(0.0) < 0.0);
  assert(std::isinf(natural_logarithm(-0.0)) &&
         natural_logarithm(-0.0) < 0.0);
  assert(std::isnan(natural_logarithm(-1.0)));
  assert(std::isfinite(natural_logarithm(smallest)));
  assert(natural_logarithm(infinity) == infinity);
  assert(std::isnan(natural_logarithm(nan)));
}

void trigonometry_operations() {
  constexpr double pi = 3.141592653589793238462643383279502884;
  constexpr auto infinity = std::numeric_limits<double>::infinity();
  constexpr auto float_infinity = std::numeric_limits<float>::infinity();

  expect_near(scale_binary(1.5, 4), 24.0, 0.0);
  assert(scale_binary(1.0, -1074) == std::numeric_limits<double>::denorm_min());
  assert(scale_binary(1.0, -1075) == 0.0);
  assert(scale_binary(-1.0, -1075) == 0.0 &&
         std::signbit(scale_binary(-1.0, -1075)));
  assert(std::isinf(scale_binary(1.0, 1024)));
  assert(std::signbit(scale_binary(-0.0, 30)));

  expect_near(sine(pi / 6.0), 0.5, 1.0e-15);
  expect_near(cosine(pi / 3.0), 0.5, 1.0e-15);
  expect_near(sine_float(static_cast<float>(pi / 6.0)), 0.5, 1.0e-6);
  expect_near(cosine_float(static_cast<float>(pi / 3.0)), 0.5, 1.0e-6);
  expect_near(atan_float(1.0f), static_cast<float>(pi / 4.0), 1.0e-6);
  expect_near(atan_double(1.0), pi / 4.0, 1.0e-15);
  expect_near(atan2_float(1.0f, -1.0f), static_cast<float>(3.0 * pi / 4.0),
              1.0e-6);
  assert(std::signbit(sine(-0.0)));
  assert(std::signbit(sine_float(-0.0f)));
  assert(cosine(-0.0) == 1.0);
  assert(cosine_float(-0.0f) == 1.0f);
  assert(std::signbit(atan_double(-0.0)));
  assert(std::signbit(atan_float(-0.0f)));
  assert(std::isnan(sine(infinity)));
  assert(std::isnan(cosine(infinity)));
  assert(std::isnan(sine_float(float_infinity)));
  assert(std::isnan(cosine_float(float_infinity)));
  expect_near(atan_double(infinity), pi / 2.0, 1.0e-15);
  expect_near(atan_float(-float_infinity), static_cast<float>(-pi / 2.0), 1.0e-6);
  assert(std::signbit(atan2_float(-0.0f, 1.0f)));
  expect_near(atan2_float(0.0f, -1.0f), static_cast<float>(pi), 1.0e-6);
  expect_near(atan2_float(-0.0f, -1.0f), static_cast<float>(-pi), 1.0e-6);
  expect_near(atan2_float(float_infinity, -float_infinity),
              static_cast<float>(3.0 * pi / 4.0), 1.0e-6);

  const auto tail = 0.125;
  expect_near(kernel_cosine(pi / 3.0, tail), std::cos(pi / 3.0 + tail),
              1.0e-15);
  expect_near(kernel_sine(pi / 6.0, tail, 1), std::sin(pi / 6.0 + tail),
              1.0e-15);
  expect_near(kernel_sine(pi / 6.0, tail, 0), std::sin(pi / 6.0), 1.0e-15);
  expect_near(kernel_cosine_float(pi / 3.0),
              static_cast<float>(std::cos(pi / 3.0)), 1.0e-6);
  expect_near(kernel_sine_float(pi / 6.0),
              static_cast<float>(std::sin(pi / 6.0)), 1.0e-6);
  initialize_trigonometry_data();
  initialize_trigonometry_data();
}

void compatibility_operations() {
  const auto angle = 0.37;
  expect_near(kernel_f924(angle, 0), static_cast<float>(std::tan(angle)),
              1.0e-6);
  expect_near(kernel_f924(angle, 1),
              static_cast<float>(-1.0 / std::tan(angle)), 1.0e-6);
  expect_near(kernel_f1335(0.25),
              std::asin(std::sqrt(0.25)) / std::sqrt(0.25) - 1.0, 1.0e-15);
  assert(kernel_f1335(0.0) == 0.0);
  initialize_logarithm_data();
  initialize_logarithm_data();
}

void power_operations() {
  constexpr auto infinity = std::numeric_limits<double>::infinity();
  constexpr auto nan = std::numeric_limits<double>::quiet_NaN();

  assert(classify_integer_exponent(0.0) == IntegerParity::non_integer);
  assert(classify_integer_exponent(-0.0) == IntegerParity::non_integer);
  assert(classify_integer_exponent(std::numeric_limits<double>::denorm_min()) ==
         IntegerParity::non_integer);
  assert(classify_integer_exponent(0.5) == IntegerParity::non_integer);
  assert(classify_integer_exponent(1.5) == IntegerParity::non_integer);
  assert(classify_integer_exponent(1.0) == IntegerParity::odd);
  assert(classify_integer_exponent(2.0) == IntegerParity::even);
  assert(classify_integer_exponent(3.0) == IntegerParity::odd);
  assert(classify_integer_exponent(-3.0) == IntegerParity::odd);
  assert(classify_integer_exponent(0x1p52) == IntegerParity::even);
  assert(classify_integer_exponent(0x1p52 + 1.0) == IntegerParity::odd);
  assert(classify_integer_exponent(0x1p53 - 1.0) == IntegerParity::odd);
  assert(classify_integer_exponent(0x1p53) == IntegerParity::even);
  assert(classify_integer_exponent(0x1p54) == IntegerParity::even);
  assert(classify_integer_exponent(infinity) == IntegerParity::even);
  assert(classify_integer_exponent(nan) == IntegerParity::even);

  expect_near(power_value(2.0, 10.0), 1024.0, 0.0);
  expect_near(table_power(9.0, 0.5), 3.0, 0.0);
  assert(std::isnan(power_value(-2.0, 0.5)));
  assert(power_value(-2.0, 3.0) == -8.0);
  assert(power_value(nan, 0.0) == 1.0);
  assert(power_value(1.0, nan) == 1.0);
  assert(power_value(2.0, -infinity) == 0.0);
  assert(power_value(0.5, infinity) == 0.0);
  assert(power_value(-0.0, 3.0) == 0.0 &&
         std::signbit(power_value(-0.0, 3.0)));
  assert(power_value(-0.0, -3.0) == -infinity);
  assert(power_value(-infinity, 3.0) == -infinity);
}

}  // namespace

int main() {
  elementary_operations();
  trigonometry_operations();
  compatibility_operations();
  power_operations();
}

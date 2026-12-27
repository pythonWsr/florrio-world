#include "core/power.hpp"

#include <bit>
#include <cmath>

namespace florr::client::core {
namespace {

constexpr std::uint64_t sign_mask = 0x8000000000000000ull;
constexpr std::uint64_t magnitude_mask = 0x7fffffffffffffffull;
constexpr std::uint64_t one_bits = 0x3ff0000000000000ull;
constexpr std::uint64_t twice_infinity = 0xffe0000000000000ull;
constexpr std::uint64_t twice_one = 0x7fe0000000000000ull;

double force_overflow(LinearMemory memory, std::uint32_t stack_pointer,
                      std::uint32_t negative) noexcept {
  const auto scratch = stack_pointer - 16;
  memory.store<double>(scratch, 8, negative != 0 ? -0x1p+769 : 0x1p+769);
  return memory.load<double>(scratch, 8) * 0x1p+769;
}

double force_underflow(LinearMemory memory, std::uint32_t stack_pointer,
                       std::uint32_t negative) noexcept {
  const auto scratch = stack_pointer - 16;
  memory.store<double>(scratch, 8, negative != 0 ? -0x1p-767 : 0x1p-767);
  return memory.load<double>(scratch, 8) * 0x1p-767;
}

// The slow reconstruction is inlined in f481 and owns one extra stack frame.
double reconstruct_extreme_power(LinearMemory memory,
                                  std::uint32_t& stack_pointer,
                                  double correction, std::uint64_t scale_bits,
                                  std::uint64_t rounded_exponent) noexcept {
  const auto frame = stack_pointer - 16;
  stack_pointer = frame;
  double result;
  if ((rounded_exponent & 0x80000000ull) == 0) {
    const double scale =
        std::bit_cast<double>(scale_bits - 4544132024016830464ull);
    result = (scale * correction + scale) * 0x1p+1009;
  } else {
    scale_bits += 4602678819172646912ull;
    const double scale = std::bit_cast<double>(scale_bits);
    const double product = scale * correction;
    double sum = product + scale;
    if (std::fabs(sum) < 1.0) {
      memory.store<std::uint64_t>(frame, 8, 4503599627370496ull);
      const double underflow = memory.load<double>(frame, 8) * 0x1p-1022;
      memory.store<double>(frame, 8, underflow);
      const double signed_zero = std::bit_cast<double>(scale_bits & sign_mask);
      const double unit = sum < 0.0 ? -1.0 : 1.0;
      const double shifted = sum + unit;
      const double product_error = product + (scale - sum);
      const double shift_error = sum + (unit - shifted);
      sum = (shifted + (product_error + shift_error)) - unit;
      if (sum == 0.0) sum = signed_zero;
    }
    result = sum * 0x1p-1022;
  }
  stack_pointer = frame + 16;
  return result;
}

double power_body(LinearMemory memory, std::uint32_t& stack_pointer,
                   std::uint32_t frame, double base, double exponent) noexcept {
  auto exponent_bits = std::bit_cast<std::uint64_t>(exponent);
  const auto exponent_top = static_cast<std::uint32_t>(exponent_bits >> 52);
  const auto exponent_field = exponent_top & 2047u;
  const auto exponent_range = exponent_field - 1086u;
  auto base_bits = std::bit_cast<std::uint64_t>(base);
  auto base_top = static_cast<std::uint32_t>(base_bits >> 52);
  std::uint32_t sign_bias = 0;
  const bool ordinary_inputs =
      exponent_range > 0xffffff7fu && base_top - 2047u >= 0xfffff802u;

  if (!ordinary_inputs) {
    const auto doubled_exponent = exponent_bits << 1;
    if (doubled_exponent - 1 >= twice_infinity - 1) {
      if (base_bits == one_bits || doubled_exponent == 0) return 1.0;
      const auto doubled_base = base_bits << 1;
      if (!(doubled_exponent < twice_infinity + 1 &&
            doubled_base <= twice_infinity)) {
        return base + exponent;
      }
      if (doubled_base == twice_one) return 1.0;
      const bool return_zero =
          (doubled_base > twice_one - 1) != ((exponent_bits & sign_mask) == 0);
      const double squared_exponent = exponent * exponent;
      return return_zero ? 0.0 : squared_exponent;
    }

    if ((base_bits << 1) - 1 >= twice_infinity - 1) {
      double result = base * base;
      if ((base_bits & sign_mask) != 0) {
        if (classify_integer_exponent(exponent_bits) == IntegerParity::odd) {
          result = -result;
        }
      }
      if ((exponent_bits & sign_mask) == 0) return result;
      memory.store<double>(frame, 8, 1.0 / result);
      return memory.load<double>(frame, 8);
    }

    if ((base_bits & sign_mask) != 0) {
      const auto parity = classify_integer_exponent(exponent_bits);
      if (parity == IntegerParity::non_integer) {
        const double difference = base - base;
        return difference / difference;
      }
      base_top &= 2047u;
      sign_bias = static_cast<std::uint32_t>(parity == IntegerParity::odd) << 18;
      base_bits &= magnitude_mask;
    }

    if (exponent_range <= 0xffffff7fu) {
      if (base_bits == one_bits) return 1.0;
      if (exponent_field <= 957u) {
        return (base_bits > one_bits ? exponent : -exponent) + 1.0;
      }
      if ((exponent_top < 2048u) != (base_bits < one_bits + 1)) {
        return force_overflow(memory, stack_pointer, 0);
      }
      return force_underflow(memory, stack_pointer, 0);
    }

    if (base_top == 0) {
      base_bits = (std::bit_cast<std::uint64_t>(base * 0x1p+52) & magnitude_mask) -
                  234187180623265792ull;
    }
  }

  const double exponent_high =
      std::bit_cast<double>(exponent_bits & 0xfffffffff8000000ull);
  const auto offset = base_bits - 4604531861337669632ull;
  const auto normalized_bits = base_bits - (offset & 0xfff0000000000000ull);
  const double normalized_high = std::bit_cast<double>(
      (normalized_bits + 0x80000000ull) & 0xffffffff00000000ull);
  const auto log_index =
      (static_cast<std::uint32_t>(offset >> 45) & 127u) << 5;
  const double inverse_center = memory.load<double>(log_index + 10016);
  const double reduced_high = normalized_high * inverse_center + -1.0;
  const double quadratic_coefficient = memory.load<double>(9960);
  const double coefficient_high = reduced_high * quadratic_coefficient;
  const double quadratic_high = reduced_high * coefficient_high;
  const double binary_exponent =
      static_cast<double>(static_cast<std::int32_t>(
          std::bit_cast<std::int64_t>(offset) >> 52));
  const double log_center_high =
      binary_exponent * memory.load<double>(9944) +
      memory.load<double>(log_index + 10032);
  const double reduced_low =
      inverse_center * (std::bit_cast<double>(normalized_bits) - normalized_high);
  const double reduced = reduced_high + reduced_low;
  const double linear_sum = log_center_high + reduced;
  const double log_high = linear_sum + quadratic_high;
  const double coefficient = quadratic_coefficient * reduced;
  const double quadratic_error = quadratic_high + (linear_sum - log_high);
  const double reduction_error = reduced_low * (coefficient_high + coefficient);
  const double log_center_low =
      binary_exponent * memory.load<double>(9952) +
      memory.load<double>(log_index + 10040);
  const double linear_error = reduced + (log_center_high - linear_sum);
  const double log_error =
      quadratic_error + (reduction_error + (log_center_low + linear_error));
  const double scaled_square = reduced * coefficient;
  const double scaled_cube = reduced * scaled_square;
  double polynomial = reduced * memory.load<double>(10008);
  polynomial = polynomial + memory.load<double>(10000);
  polynomial = scaled_square * polynomial;
  polynomial = polynomial +
               (reduced * memory.load<double>(9992) + memory.load<double>(9984));
  polynomial = scaled_square * polynomial;
  polynomial = polynomial +
               (reduced * memory.load<double>(9976) + memory.load<double>(9968));
  polynomial = scaled_cube * polynomial;
  const double log_low = log_error + polynomial;
  const double logarithm = log_high + log_low;
  const double logarithm_high = std::bit_cast<double>(
      std::bit_cast<std::uint64_t>(logarithm) & 0xfffffffff8000000ull);
  const double product_high = exponent_high * logarithm_high;
  const auto product_bits = std::bit_cast<std::uint64_t>(product_high);
  const auto product_exponent =
      static_cast<std::uint32_t>(product_bits >> 52) & 2047u;
  bool ordinary_product = product_exponent - 969u < 63u;
  if (!ordinary_product) {
    if (product_exponent <= 968u) {
      const double result = product_high + 1.0;
      return sign_bias != 0 ? -result : result;
    }
    if (product_exponent >= 1033u) {
      if ((product_bits & sign_mask) != 0) {
        return force_underflow(memory, stack_pointer, sign_bias);
      }
      return force_overflow(memory, stack_pointer, sign_bias);
    }
  }

  const double logarithm_error =
      (log_low + (log_high - logarithm)) + (logarithm - logarithm_high);
  const double product_low =
      (exponent - exponent_high) * logarithm_high + logarithm_error * exponent;
  const double exponent_shift = memory.load<double>(7792);
  const double rounded =
      product_high * memory.load<double>(7784) + exponent_shift;
  const double integral_exponent = rounded - exponent_shift;
  const double reduced_product =
      product_low +
      (integral_exponent * memory.load<double>(7808) +
       (integral_exponent * memory.load<double>(7800) + product_high));
  const double square = reduced_product * reduced_product;
  const double fourth = square * square;
  const double fourth_term =
      fourth * (reduced_product * memory.load<double>(7840) +
                memory.load<double>(7832));
  const double square_term =
      square * (reduced_product * memory.load<double>(7824) +
                memory.load<double>(7816));
  const auto rounded_bits = std::bit_cast<std::uint64_t>(rounded);
  const auto exp_index = (static_cast<std::uint32_t>(rounded_bits) << 4) & 2032u;
  const double table_tail = memory.load<double>(exp_index + 7896);
  const double correction =
      fourth_term + (square_term + (table_tail + reduced_product));
  const auto scale_bits =
      memory.load<std::uint64_t>(exp_index + 7904) +
      ((rounded_bits + static_cast<std::uint64_t>(sign_bias)) << 45);
  if (!ordinary_product) {
    return reconstruct_extreme_power(
        memory, stack_pointer, correction, scale_bits, rounded_bits);
  }
  const double scale = std::bit_cast<double>(scale_bits);
  return scale * correction + scale;
}

}  // namespace

IntegerParity classify_integer_exponent(std::uint64_t bits) noexcept {
  const auto exponent = static_cast<std::uint32_t>(bits >> 52) & 2047u;
  if (exponent < 1023u) return IntegerParity::non_integer;
  if (exponent > 1075u) return IntegerParity::even;
  const auto unit_bit = std::uint64_t{1} << (1075u - exponent);
  if ((bits & (unit_bit - 1)) != 0) return IntegerParity::non_integer;
  return (bits & unit_bit) == 0 ? IntegerParity::even : IntegerParity::odd;
}

double table_power(LinearMemory memory, std::uint32_t& stack_pointer,
                   double base, double exponent) noexcept {
  const auto frame = stack_pointer - 16;
  stack_pointer = frame;
  const double result = power_body(memory, stack_pointer, frame, base, exponent);
  stack_pointer = frame + 16;
  return result;
}

}  // namespace florr::client::core

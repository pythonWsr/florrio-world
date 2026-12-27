#include "core/elementary_math.hpp"

#include <bit>
#include <cmath>
#include <limits>

namespace florr::client::core {

double next_after(double value, double toward) noexcept {
  constexpr std::uint64_t magnitude_mask = 0x7fffffffffffffffull;
  constexpr std::uint64_t infinity = 0x7ff0000000000000ull;
  const auto value_bits = std::bit_cast<std::uint64_t>(value);
  const auto toward_bits = std::bit_cast<std::uint64_t>(toward);
  const auto value_magnitude = value_bits & magnitude_mask;
  const auto toward_magnitude = toward_bits & magnitude_mask;
  if (toward_magnitude >= infinity + 1 || value_magnitude > infinity) {
    return value + toward;
  }
  if (value_bits == toward_bits) return toward;
  if (value_magnitude == 0) {
    if (toward_magnitude == 0) return toward;
    return std::bit_cast<double>((toward_bits & ~magnitude_mask) | 1);
  }
  const auto same_sign = ((value_bits ^ toward_bits) >> 63) == 0;
  const auto result = same_sign && toward_magnitude >= value_magnitude
                          ? value_bits + 1
                          : value_bits - 1;
  return std::bit_cast<double>(result);
}

double exponential_minus_one(double value) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  const auto magnitude_high =
      static_cast<std::uint32_t>(bits >> 32) & 0x7fffffffu;
  std::int32_t scale_exponent = 0;
  double correction = 0.0;

  if (magnitude_high >= 1078159482u) {
    if ((bits & 0x7fffffffffffffffull) > 0x7ff0000000000000ull) return value;
    if ((bits >> 63) != 0) return -1.0;
    if (value > 0x1.62e42fefa39efp+9) return value * 0x1p+1023;
  } else if (magnitude_high < 1071001155u) {
    if (magnitude_high < 1016070144u) return value;
  }

  if (magnitude_high >= 1071001155u) {
    double high;
    double low;
    if (magnitude_high <= 1072734897u) {
      if ((bits >> 63) == 0) {
        scale_exponent = 1;
        low = 0x1.a39ef35793c76p-33;
        high = value + -0x1.62e42feep-1;
      } else {
        scale_exponent = -1;
        low = -0x1.a39ef35793c76p-33;
        high = value + 0x1.62e42feep-1;
      }
    } else {
      const double nearest = value * 0x1.71547652b82fep+0 +
                             std::copysign(0.5, value);
      scale_exponent = std::fabs(nearest) < 0x1p+31
                           ? static_cast<std::int32_t>(nearest)
                           : std::numeric_limits<std::int32_t>::min();
      const auto exponent = static_cast<double>(scale_exponent);
      low = exponent * 0x1.a39ef35793c76p-33;
      high = value + exponent * -0x1.62e42feep-1;
    }
    value = high - low;
    correction = (high - value) - low;
  }

  const double half_value = value * 0.5;
  const double half_square = value * half_value;
  double polynomial = half_square * -0x1.afdb76e09c32dp-23;
  polynomial = polynomial + 0x1.0cfca86e65239p-18;
  polynomial = half_square * polynomial + -0x1.4ce199eaadbb7p-14;
  polynomial = half_square * polynomial + 0x1.a01a019fe5585p-10;
  polynomial = half_square * polynomial + -0x1.11111111110f4p-5;
  polynomial = half_square * polynomial + 1.0;
  const double denominator_part = 3.0 - polynomial * half_value;
  const double error =
      half_square * ((polynomial - denominator_part) /
                     (6.0 - value * denominator_part));
  if (scale_exponent == 0) return value - (value * error - half_square);

  const double adjusted_error =
      (value * (error - correction) - correction) - half_square;
  if (scale_exponent == -1) return (value - adjusted_error) * 0.5 + -0.5;
  if (scale_exponent == 1) {
    if (value < -0.25) return (adjusted_error - (value + 0.5)) * -2.0;
    const double difference = value - adjusted_error;
    return (difference + difference) + 1.0;
  }

  const auto exponent = static_cast<std::uint32_t>(scale_exponent);
  const double scale = std::bit_cast<double>(
      static_cast<std::uint64_t>(exponent + 1023u) << 52);
  if (exponent >= 57u) {
    const double difference = (value - adjusted_error) + 1.0;
    const double overflow_scale = (difference + difference) * 0x1p+1023;
    const double ordinary_scale = difference * scale;
    return (scale_exponent == 1024 ? overflow_scale : ordinary_scale) + -1.0;
  }

  const double inverse_scale = std::bit_cast<double>(
      static_cast<std::uint64_t>(1023u - exponent) << 52);
  const double small_exponent =
      (1.0 - inverse_scale) + (value - adjusted_error);
  const double large_exponent =
      (value - (adjusted_error + inverse_scale)) + 1.0;
  return (exponent <= 19u ? small_exponent : large_exponent) * scale;
}

double natural_logarithm(LinearMemory memory, std::uint32_t stack_pointer,
                         double value) noexcept {
  auto bits = std::bit_cast<std::uint64_t>(value);
  if (bits - 4606619468846596096ull <= 854320534781951ull) {
    if (bits == 4607182418800017408ull) return 0.0;
    const double reduced = value + -1.0;
    const double splitter = reduced * 0x1p+27;
    const double high_part = (reduced + splitter) - splitter;
    const double quadratic_coefficient = memory.load<double>(1080);
    const double quadratic = (high_part * high_part) * quadratic_coefficient;
    const double high = reduced + quadratic;
    const double square = reduced * reduced;
    const double cube = reduced * square;
    double polynomial =
        cube * memory.load<double>(1160) +
        (square * memory.load<double>(1152) +
         (reduced * memory.load<double>(1144) + memory.load<double>(1136)));
    polynomial =
        cube * polynomial +
        (square * memory.load<double>(1128) +
         (reduced * memory.load<double>(1120) + memory.load<double>(1112)));
    polynomial =
        cube * polynomial +
        (square * memory.load<double>(1104) +
         (reduced * memory.load<double>(1096) + memory.load<double>(1088)));
    polynomial = cube * polynomial;
    const double split_correction =
        ((reduced - high_part) * quadratic_coefficient) * (reduced + high_part);
    const double sum_correction = quadratic + (reduced - high);
    return high + (polynomial + (split_correction + sum_correction));
  }

  const auto top = static_cast<std::uint32_t>(bits >> 48);
  if (top - 32752u <= 0xffff801fu) {
    if ((bits & 0x7fffffffffffffffull) == 0) {
      const auto scratch = stack_pointer - 16;
      memory.store<double>(scratch, 8, -1.0);
      return memory.load<double>(scratch, 8) / 0.0;
    }
    if (bits == 0x7ff0000000000000ull) return value;
    if ((top & 32752u) == 32752u || top > 32767u) {
      const double difference = value - value;
      return difference / difference;
    }
    bits = std::bit_cast<std::uint64_t>(value * 0x1p+52) -
           234187180623265792ull;
  }

  const auto delta = bits - 4604367669032910848ull;
  const double exponent =
      static_cast<double>(static_cast<std::int32_t>(
          std::bit_cast<std::int64_t>(delta) >> 52));
  const double scaled_high = exponent * memory.load<double>(1024);
  const auto index = (static_cast<std::uint32_t>(delta >> 45) & 127u) << 4;
  const double high = scaled_high + memory.load<double>(index + 1176);
  const double inverse_center = memory.load<double>(index + 1168);
  const double normalized =
      std::bit_cast<double>(bits - (delta & 0xfff0000000000000ull));
  const double centered_high = normalized - memory.load<double>(index + 3216);
  const double centered = centered_high - memory.load<double>(index + 3224);
  const double reduced = inverse_center * centered;
  const double result_high = high + reduced;
  const double square = reduced * reduced;
  const double cube = reduced * square;
    double polynomial =
        square * (reduced * memory.load<double>(1072) +
                  memory.load<double>(1064)) +
        (reduced * memory.load<double>(1056) + memory.load<double>(1048));
  polynomial = cube * polynomial;
  const double quadratic = square * memory.load<double>(1040);
  const double scaled_low = exponent * memory.load<double>(1032);
  const double sum_correction = reduced + (high - result_high);
  const double tail = polynomial + (quadratic + (scaled_low + sum_correction));
  return result_high + tail;
}

}  // namespace florr::client::core

#include "core/scalar_animation.hpp"

#include <bit>
#include <cmath>

namespace florr::client::core {
namespace {

constexpr std::uint64_t sign_bit = 0x8000000000000000ull;
constexpr std::uint64_t fraction_bits = 0x000fffffffffffffull;
constexpr std::uint64_t implicit_bit = 0x0010000000000000ull;
constexpr double turn = 0x1.921fb54442d18p+2;
constexpr double half_turn = 0x1.921fb54442d18p+1;

std::uint64_t normalized_significand(std::uint64_t bits, int& exponent) noexcept {
  if (exponent) return (bits & fraction_bits) | implicit_bit;
  auto leading = bits << 12;
  while (!(leading & sign_bit)) {
    --exponent;
    leading <<= 1;
  }
  return bits << (1 - exponent);
}

double interpolation_fraction(double now, double timestamp) noexcept {
  const double fraction = (now - timestamp) / 120.0;
  if (std::isnan(fraction)) return fraction + 0.0;
  if (fraction <= 0.0) return 0.0;
  return fraction < 1.0 ? fraction : 1.0;
}

double sample_double(LinearMemory memory, std::uint32_t address,
                     std::uint32_t offset, ScalarClock clock) noexcept {
  if (!memory.load<std::uint8_t>(address, offset + 24))
    return memory.load<double>(address, offset + 8);
  const double now = clock.now();
  const double target = memory.load<double>(address, offset + 8);
  const double previous = memory.load<double>(address, offset);
  const double fraction =
      interpolation_fraction(now, memory.load<double>(address, offset + 16));
  return (target - previous) * fraction + previous;
}

void replace_pending_coordinate(LinearMemory memory, std::uint32_t transform,
                                std::uint32_t scalar_offset,
                                std::uint32_t pending_offset,
                                ScalarClock clock) noexcept {
  if (!memory.load<std::uint8_t>(transform, pending_offset + 8)) return;
  const double target = memory.load<double>(transform, pending_offset);
  if (memory.load<std::uint8_t>(transform, scalar_offset + 24)) {
    const double current = sample_double(memory, transform, scalar_offset, clock);
    memory.store<double>(transform, scalar_offset, current);
    memory.store<double>(transform, scalar_offset + 16, clock.now());
    if (!memory.load<std::uint8_t>(transform, scalar_offset + 24))
      memory.store<std::uint8_t>(transform, scalar_offset + 24, 1);
    memory.store<double>(transform, scalar_offset + 8, target);
  } else {
    memory.store<double>(transform, scalar_offset + 8, target);
    memory.store<double>(transform, scalar_offset + 16, clock.now());
    if (!memory.load<std::uint8_t>(transform, scalar_offset + 24))
      memory.store<std::uint8_t>(transform, scalar_offset + 24, 1);
    memory.store<double>(transform, scalar_offset,
                         memory.load<double>(transform, scalar_offset + 8));
  }
  if (memory.load<std::uint8_t>(transform, pending_offset + 8))
    memory.store<std::uint8_t>(transform, pending_offset + 8, 0);
}

}  // namespace

double scalar_remainder(double dividend, double divisor) noexcept {
  const auto dividend_bits = std::bit_cast<std::uint64_t>(dividend);
  const auto divisor_bits = std::bit_cast<std::uint64_t>(divisor);
  const auto dividend_magnitude = dividend_bits << 1;
  const auto divisor_magnitude = divisor_bits << 1;
  int dividend_exponent = static_cast<int>((dividend_bits >> 52) & 2047);
  int divisor_exponent = static_cast<int>((divisor_bits >> 52) & 2047);

  if (!divisor_magnitude ||
      (divisor_bits & ~sign_bit) > 0x7ff0000000000000ull ||
      dividend_exponent == 2047) {
    const double product = dividend * divisor;
    return product / product;
  }
  if (divisor_magnitude >= dividend_magnitude)
    return dividend_magnitude == divisor_magnitude ? dividend * 0.0 : dividend;

  auto remainder = normalized_significand(dividend_bits, dividend_exponent);
  const auto denominator = normalized_significand(divisor_bits, divisor_exponent);
  while (dividend_exponent > divisor_exponent) {
    const auto difference = remainder - denominator;
    if (!(difference & sign_bit)) {
      remainder = difference;
      if (!remainder) return dividend * 0.0;
    }
    remainder <<= 1;
    --dividend_exponent;
  }
  const auto difference = remainder - denominator;
  if (!(difference & sign_bit)) {
    remainder = difference;
    if (!remainder) return dividend * 0.0;
  }
  while (remainder <= fraction_bits) {
    --dividend_exponent;
    remainder <<= 1;
  }
  if (dividend_exponent > 0) {
    remainder = (remainder - implicit_bit) |
                (static_cast<std::uint64_t>(dividend_exponent) << 52);
  } else {
    remainder >>= 1 - dividend_exponent;
  }
  return std::bit_cast<double>(remainder | (dividend_bits & sign_bit));
}

double interpolate_scalar(LinearMemory memory, std::uint32_t scalar,
                          ScalarClock clock) noexcept {
  return sample_double(memory, scalar, 0, clock);
}

double interpolate_scalar_at(LinearMemory memory, std::uint32_t address,
                             std::uint32_t offset, ScalarClock clock) noexcept {
  return sample_double(memory, address, offset, clock);
}

float interpolate_float_scalar(LinearMemory memory, std::uint32_t scalar,
                               ScalarClock clock) noexcept {
  if (!memory.load<std::uint8_t>(scalar, 16)) return memory.load<float>(scalar);
  const double now = clock.now();
  const float target = memory.load<float>(scalar);
  const float previous = memory.load<float>(scalar, 4);
  const float difference = target - previous;
  const double fraction =
      interpolation_fraction(now, memory.load<double>(scalar, 8));
  return static_cast<float>(static_cast<double>(difference) * fraction +
                            static_cast<double>(previous));
}

double interpolate_angle(LinearMemory memory, std::uint32_t scalar,
                         ScalarClock clock) noexcept {
  if (!memory.load<std::uint8_t>(scalar, 24)) return memory.load<double>(scalar, 8);
  const double now = clock.now();
  const double target_remainder = scalar_remainder(memory.load<double>(scalar, 8), turn);
  const double previous_remainder = scalar_remainder(memory.load<double>(scalar), turn);
  const double fraction =
      interpolation_fraction(now, memory.load<double>(scalar, 16));

  double previous = previous_remainder;
  if (previous < -half_turn) previous += turn;
  if (previous > half_turn) previous += -turn;
  double target = target_remainder;
  if (target < -half_turn) target += turn;
  if (target > half_turn) target += -turn;
  double distance = std::abs(previous - target);
  double candidate = previous + turn;
  if (std::abs(candidate - target) < distance) {
    do {
      distance = std::abs(candidate - target);
      previous = candidate;
      candidate += turn;
    } while (distance > std::abs(candidate - target));
  }
  candidate = previous + -turn;
  if (distance > std::abs(candidate - target)) {
    do {
      previous = candidate;
      candidate += -turn;
    } while (std::abs(candidate - target) < std::abs(previous - target));
  }
  return (target - previous) * fraction + previous;
}

void snap_pending_transform(LinearMemory memory, std::uint32_t transform,
                            ScalarClock clock) noexcept {
  replace_pending_coordinate(memory, transform, 64, 160, clock);
  replace_pending_coordinate(memory, transform, 96, 176, clock);
  double angle;
  if (!memory.load<std::uint8_t>(transform, 200)) {
    angle = memory.load<double>(transform, 136);
  } else {
    angle = memory.load<double>(transform, 192);
    if (memory.load<std::uint8_t>(transform, 152)) {
      const double current = interpolate_angle(memory, transform + 128, clock);
      memory.store<double>(transform, 128, current);
      memory.store<double>(transform, 144, clock.now());
      if (!memory.load<std::uint8_t>(transform, 152))
        memory.store<std::uint8_t>(transform, 152, 1);
      memory.store<double>(transform, 136, angle);
    } else {
      memory.store<double>(transform, 136, angle);
      memory.store<double>(transform, 144, clock.now());
      if (!memory.load<std::uint8_t>(transform, 152))
        memory.store<std::uint8_t>(transform, 152, 1);
      angle = memory.load<double>(transform, 136);
    }
    if (memory.load<std::uint8_t>(transform, 200))
      memory.store<std::uint8_t>(transform, 200, 0);
  }
  memory.store<double>(transform, 128, angle);
  memory.store<double>(transform, 64, memory.load<double>(transform, 72));
  memory.store<double>(transform, 96, memory.load<double>(transform, 104));
}

}  // namespace florr::client::core

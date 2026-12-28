#include "core/scalar_animation.hpp"

#include <cmath>

namespace florr::client::core {
namespace {

constexpr double turn = 0x1.921fb54442d18p+2;
constexpr double half_turn = 0x1.921fb54442d18p+1;

double interpolation_fraction(double now, double timestamp) noexcept {
  const double fraction = (now - timestamp) / 120.0;
  if (std::isnan(fraction)) return fraction + 0.0;
  if (fraction <= 0.0) return 0.0;
  return fraction < 1.0 ? fraction : 1.0;
}

void replace_pending_coordinate(ScalarAnimation& scalar,
                                std::optional<double>& pending,
                                ScalarClock clock) noexcept {
  if (!pending) return;
  const double target = *pending;
  scalar.previous =
      scalar.active ? interpolate_scalar(scalar, clock) : target;
  scalar.timestamp = clock.now();
  scalar.active = true;
  scalar.target = target;
  pending.reset();
}

}  // namespace

double scalar_remainder(double dividend, double divisor) noexcept {
  return std::fmod(dividend, divisor);
}

double interpolate_scalar(const ScalarAnimation& scalar,
                          ScalarClock clock) noexcept {
  if (!scalar.active) return scalar.target;
  const double fraction = interpolation_fraction(clock.now(), scalar.timestamp);
  return (scalar.target - scalar.previous) * fraction + scalar.previous;
}

float interpolate_float_scalar(const FloatScalarAnimation& scalar,
                               ScalarClock clock) noexcept {
  if (!scalar.active) return scalar.target;
  const float difference = scalar.target - scalar.previous;
  const double fraction = interpolation_fraction(clock.now(), scalar.timestamp);
  return static_cast<float>(static_cast<double>(difference) * fraction +
                            static_cast<double>(scalar.previous));
}

double interpolate_angle(const ScalarAnimation& scalar,
                         ScalarClock clock) noexcept {
  if (!scalar.active) return scalar.target;
  const double now = clock.now();
  const double target_remainder = scalar_remainder(scalar.target, turn);
  const double previous_remainder = scalar_remainder(scalar.previous, turn);
  const double fraction = interpolation_fraction(now, scalar.timestamp);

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

void snap_pending_transform(TransformAnimation& transform,
                            ScalarClock clock) noexcept {
  replace_pending_coordinate(transform.x, transform.pending_x, clock);
  replace_pending_coordinate(transform.y, transform.pending_y, clock);
  if (transform.pending_angle) {
    const double target = *transform.pending_angle;
    if (transform.angle.active) {
      transform.angle.previous = interpolate_angle(transform.angle, clock);
    }
    transform.angle.timestamp = clock.now();
    transform.angle.active = true;
    transform.angle.target = target;
    transform.pending_angle.reset();
  }
  transform.angle.previous = transform.angle.target;
  transform.x.previous = transform.x.target;
  transform.y.previous = transform.y.target;
}

}  // namespace florr::client::core

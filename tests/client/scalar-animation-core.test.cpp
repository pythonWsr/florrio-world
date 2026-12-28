#include "core/scalar_animation.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>

namespace {

using namespace florr::client::core;

constexpr double turn = 0x1.921fb54442d18p+2;
constexpr double half_turn = 0x1.921fb54442d18p+1;

struct Clock {
  double value{};
  double increment{};
  std::size_t calls{};

  ScalarClock source() noexcept {
    return {this, [](void* context) noexcept {
              auto& clock = *static_cast<Clock*>(context);
              const auto value = clock.value;
              clock.value += clock.increment;
              ++clock.calls;
              return value;
            }};
  }
};

void scalar_progress() {
  Clock clock{.value = 160.0};
  ScalarAnimation scalar{
      .previous = 5.0,
      .target = 17.0,
      .timestamp = 100.0,
  };
  assert(interpolate_scalar(scalar, clock.source()) == 17.0);
  assert(clock.calls == 0);
  scalar.active = true;
  assert(interpolate_scalar(scalar, clock.source()) == 11.0);
  clock.value = 90.0;
  assert(interpolate_scalar(scalar, clock.source()) == 5.0);
  clock.value = 220.0;
  assert(interpolate_scalar(scalar, clock.source()) == 17.0);
  clock.value = 300.0;
  assert(interpolate_scalar(scalar, clock.source()) == 17.0);
  clock.value = std::numeric_limits<double>::quiet_NaN();
  assert(std::isnan(interpolate_scalar(scalar, clock.source())));

  FloatScalarAnimation narrow{
      .previous = 7.0f,
      .target = 15.0f,
      .timestamp = 40.0,
  };
  const auto calls = clock.calls;
  assert(interpolate_float_scalar(narrow, clock.source()) == 15.0f);
  assert(clock.calls == calls);
  narrow.active = true;
  clock.value = 70.0;
  assert(interpolate_float_scalar(narrow, clock.source()) == 9.0f);
}

void angular_progress() {
  Clock clock{.value = 60.0};
  const ScalarAnimation crossing{
      .previous = half_turn - 0.25,
      .target = -half_turn + 0.25,
      .active = true,
  };
  assert(std::abs(interpolate_angle(crossing, clock.source()) + half_turn) <
         1e-14);
  const ScalarAnimation reverse{
      .previous = -half_turn + 0.25,
      .target = half_turn - 0.25,
      .active = true,
  };
  assert(std::abs(interpolate_angle(reverse, clock.source()) - half_turn) <
         1e-14);
  const ScalarAnimation repeated{
      .previous = 4.0 * turn + 0.5,
      .target = -3.0 * turn + 1.5,
      .active = true,
  };
  assert(interpolate_angle(repeated, clock.source()) == 1.0);
  const ScalarAnimation half_turn_tie{
      .target = half_turn,
      .active = true,
  };
  assert(interpolate_angle(half_turn_tie, clock.source()) == half_turn / 2.0);
  const ScalarAnimation inactive{.target = 4.0 * turn};
  const auto calls = clock.calls;
  assert(interpolate_angle(inactive, clock.source()) == inactive.target);
  assert(clock.calls == calls);
}

void pending_lifecycle() {
  Clock clock{.value = 60.0, .increment = 1.0};
  TransformAnimation transform{
      .x = {.previous = 0.0,
            .target = 10.0,
            .timestamp = 0.0,
            .active = true},
      .y = {.previous = 4.0, .target = 8.0},
      .angle = {.previous = 0.5,
                .target = 1.0,
                .timestamp = 0.0,
                .active = true},
      .pending_x = 20.0,
      .pending_y = 16.0,
      .pending_angle = 1.5,
  };
  snap_pending_transform(transform, clock.source());
  assert(clock.calls == 5);
  assert(!transform.pending_x && !transform.pending_y &&
         !transform.pending_angle);
  assert(transform.x.previous == 20.0 && transform.x.target == 20.0);
  assert(transform.x.timestamp == 61.0 && transform.x.active);
  assert(transform.y.previous == 16.0 && transform.y.target == 16.0);
  assert(transform.y.timestamp == 62.0 && transform.y.active);
  assert(transform.angle.previous == 1.5 && transform.angle.target == 1.5);
  assert(transform.angle.timestamp == 64.0 && transform.angle.active);

  snap_pending_transform(transform, clock.source());
  assert(clock.calls == 5);
  transform.x.previous = -1.0;
  transform.y.previous = -2.0;
  transform.angle.previous = -3.0;
  snap_pending_transform(transform, clock.source());
  assert(transform.x.previous == transform.x.target);
  assert(transform.y.previous == transform.y.target);
  assert(transform.angle.previous == transform.angle.target);
  assert(clock.calls == 5);

  TransformAnimation inactive{
      .angle = {.target = 0.25},
      .pending_angle = -0.25,
  };
  snap_pending_transform(inactive, clock.source());
  assert(clock.calls == 6);
  assert(inactive.angle.previous == -0.25 && inactive.angle.target == -0.25);
  assert(inactive.angle.timestamp == 65.0 && inactive.angle.active);
}

void standard_remainder() {
  assert(scalar_remainder(5.5, 2.0) == 1.5);
  assert(scalar_remainder(-5.5, 2.0) == -1.5);
  assert(scalar_remainder(5.5, -2.0) == 1.5);
  assert(std::signbit(scalar_remainder(-4.0, 2.0)));
  assert(!std::signbit(scalar_remainder(4.0, 2.0)));
  assert(std::signbit(scalar_remainder(-0.0, 2.0)));
  assert(std::isnan(scalar_remainder(1.0, 0.0)));
  assert(std::isnan(
      scalar_remainder(std::numeric_limits<double>::infinity(), 2.0)));
  assert(scalar_remainder(1.0, std::numeric_limits<double>::infinity()) == 1.0);
}

}  // namespace

int main() {
  scalar_progress();
  angular_progress();
  pending_lifecycle();
  standard_remainder();
}

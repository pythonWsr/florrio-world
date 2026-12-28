#include "world/transform.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>

namespace {

using namespace florr::client::core;
using namespace florr::client::world;

constexpr double quarter_turn = 0x1.921fb54442d18p+0;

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

void near(double actual, double expected) {
  assert(std::abs(actual - expected) < 1e-12);
}

void map_rebinding() {
  Clock clock{.value = 60.0, .increment = 1.0};
  TransformState transform{
      .animation =
          {
              .x = {.previous = 1.0,
                    .target = 5.0,
                    .timestamp = 7.0,
                    .active = true},
              .y = {.previous = 2.0, .target = 6.0, .timestamp = 8.0},
              .angle = {.previous = 0.25,
                        .target = 0.5,
                        .timestamp = 9.0,
                        .active = true},
              .pending_x = 20.0,
              .pending_y = 30.0,
              .pending_angle = 1.5,
          },
      .bound_map = TransformMapId{1},
  };

  assert(!rebind_transform_map(transform, TransformMapId{1}, clock.source()));
  assert(transform.animation.pending_x == 20.0);
  assert(transform.animation.pending_y == 30.0);
  assert(transform.animation.pending_angle == 1.5);
  assert(transform.animation.x.previous == 1.0);
  assert(clock.calls == 0);

  assert(rebind_transform_map(transform, TransformMapId{2}, clock.source()));
  assert(transform.bound_map == TransformMapId{2});
  assert(!transform.animation.pending_x && !transform.animation.pending_y &&
         !transform.animation.pending_angle);
  assert(transform.animation.x.previous == 20.0);
  assert(transform.animation.x.target == 20.0);
  assert(transform.animation.x.timestamp == 61.0);
  assert(transform.animation.x.active);
  assert(transform.animation.y.previous == 30.0);
  assert(transform.animation.y.target == 30.0);
  assert(transform.animation.y.timestamp == 62.0);
  assert(transform.animation.y.active);
  assert(transform.animation.angle.previous == 1.5);
  assert(transform.animation.angle.target == 1.5);
  assert(transform.animation.angle.timestamp == 64.0);
  assert(transform.animation.angle.active);
  assert(clock.calls == 5);

  transform.animation.x.previous = -1.0;
  transform.animation.y.previous = -2.0;
  transform.animation.angle.previous = -3.0;
  assert(!rebind_transform_map(transform, TransformMapId{2}, clock.source()));
  assert(transform.animation.x.previous == -1.0);
  assert(transform.animation.y.previous == -2.0);
  assert(transform.animation.angle.previous == -3.0);
  assert(rebind_transform_map(transform, std::nullopt, clock.source()));
  assert(!transform.bound_map);
  assert(transform.animation.x.previous == 20.0);
  assert(transform.animation.y.previous == 30.0);
  assert(transform.animation.angle.previous == 1.5);
  assert(!rebind_transform_map(transform, std::nullopt, clock.source()));
  assert(clock.calls == 5);
}

void local_sampling() {
  Clock clock{.value = 160.0};
  TransformState transform{
      .animation =
          {
              .x = {.previous = 2.0,
                    .target = 14.0,
                    .timestamp = 100.0,
                    .active = true},
              .y = {.target = -3.0},
          },
      .bound_map = TransformMapId{3},
  };
  TransformState other;
  TransformView view{
      .active_map = TransformMapId{3},
      .selected = &transform,
      .selected_offset = {7.0, -5.0},
  };
  assert((sample_local_position(transform, view, clock.source()) ==
          TransformPoint{15.0, -8.0}));
  assert(clock.calls == 1);
  view.selected = &other;
  assert((sample_local_position(transform, view, clock.source()) ==
          TransformPoint{8.0, -3.0}));
  view.selected = nullptr;
  assert((sample_local_position(transform, view, clock.source()) ==
          TransformPoint{8.0, -3.0}));
  assert(clock.calls == 3);

  transform.animation.x = {.target = 12.0};
  transform.animation.y = {.target = -4.0};
  transform.animation.pending_x = 100.0;
  transform.animation.pending_y = 200.0;
  view.active_map = TransformMapId{4};
  assert((sample_local_position(transform, view, clock.source()) ==
          TransformPoint{100.0, 200.0}));
  assert(transform.bound_map == TransformMapId{4});
  assert(!transform.animation.pending_x && !transform.animation.pending_y);
  assert(clock.calls == 7);

  Clock separate_reads{.value = 60.0, .increment = 10.0};
  transform.animation.x = {.previous = 0.0,
                           .target = 120.0,
                           .timestamp = 0.0,
                           .active = true};
  transform.animation.y = {.previous = 0.0,
                           .target = 240.0,
                           .timestamp = 0.0,
                           .active = true};
  assert((sample_local_position(transform, view, separate_reads.source()) ==
          TransformPoint{60.0, 140.0}));
  assert(separate_reads.calls == 2);
}

void composition() {
  const double local_angle = 1.0 + 0x1p-25;
  const TransformPose parent{{10.0, 20.0}, quarter_turn};
  const auto inherited =
      compose_world_transform({3.0, 4.0}, local_angle, parent, false);
  near(inherited.position.x, 6.0);
  near(inherited.position.y, 23.0);
  assert(static_cast<double>(static_cast<float>(local_angle)) != local_angle);
  assert(inherited.angle == quarter_turn + 1.0);

  const auto independent =
      compose_world_transform({3.0, 4.0}, local_angle, parent, true);
  assert(independent.position == inherited.position);
  assert(independent.angle == 1.0);
  const auto negative_zero =
      compose_world_transform({}, -0.0, parent, true);
  assert(negative_zero.angle == 0.0 && std::signbit(negative_zero.angle));
  const auto positive_zero =
      compose_world_transform({}, 0.0, parent, true);
  assert(positive_zero.angle == 0.0 && !std::signbit(positive_zero.angle));

  const double threshold = 0x1p-52;
  const TransformPoint large{0.0, 0x1p52};
  const auto skipped = compose_world_transform(
      large, 0.0, {{}, std::nextafter(threshold, 0.0)}, false);
  assert(skipped.position == large);
  const auto rotated =
      compose_world_transform(large, 0.0, {{}, threshold}, false);
  near(rotated.position.x, -1.0);
  assert(rotated.position.y == large.y);
  const auto negative =
      compose_world_transform(large, 0.0, {{}, -threshold}, false);
  near(negative.position.x, 1.0);
  assert(negative.position.y == large.y);
}

void hierarchy_and_cache() {
  Clock clock{.value = 60.0};
  TransformState parent{
      .animation =
          {
              .x = {.target = 20.0, .active = true},
              .y = {.previous = -8.0, .target = 8.0, .active = true},
              .angle = {.target = quarter_turn, .active = true},
          },
      .bound_map = TransformMapId{9},
  };
  TransformState child{
      .animation =
          {
              .x = {.previous = 2.0, .target = 10.0, .active = true},
              .y = {.target = 2.0},
              .angle = {.target = 0.125},
          },
      .bound_map = TransformMapId{9},
      .parent = &parent,
  };
  const TransformView view{
      .active_map = TransformMapId{9},
      .selected = &child,
      .selected_offset = {-1.0, 3.0},
  };

  const auto& first = resolve_world(child, view, clock.source());
  assert(&first == &child.world);
  assert(parent.resolved && child.resolved);
  assert((parent.world.position == TransformPoint{10.0, 0.0}));
  const double parent_angle =
      static_cast<double>(static_cast<float>(quarter_turn / 2.0));
  assert(parent.world.angle == parent_angle);
  const double cosine = std::cos(parent_angle);
  const double sine = std::sin(parent_angle);
  near(first.position.x, 10.0 + 5.0 * cosine - 5.0 * sine);
  near(first.position.y, 5.0 * sine + 5.0 * cosine);
  assert(first.angle == parent_angle + 0.125);
  assert(clock.calls == 4);

  const auto cached = first;
  clock.value = 120.0;
  parent.animation.x.target = 40.0;
  child.animation.x.target = 18.0;
  assert(&resolve_world(child, view, clock.source()) == &child.world);
  assert(child.world.position == cached.position);
  assert(child.world.angle == cached.angle);
  assert(clock.calls == 4);

  child.resolved = false;
  const auto& with_cached_parent = resolve_world(child, view, clock.source());
  assert((parent.world.position == TransformPoint{10.0, 0.0}));
  near(with_cached_parent.position.x, 10.0 + 17.0 * cosine - 5.0 * sine);
  near(with_cached_parent.position.y, 17.0 * sine + 5.0 * cosine);
  assert(clock.calls == 5);

  parent.resolved = false;
  child.resolved = false;
  const auto& refreshed = resolve_world(child, view, clock.source());
  assert((parent.world.position == TransformPoint{40.0, 8.0}));
  const double final_angle =
      static_cast<double>(static_cast<float>(quarter_turn));
  assert(parent.world.angle == final_angle);
  near(refreshed.position.x,
       40.0 + 17.0 * std::cos(final_angle) - 5.0 * std::sin(final_angle));
  near(refreshed.position.y,
       8.0 + 17.0 * std::sin(final_angle) + 5.0 * std::cos(final_angle));
  assert(refreshed.angle == final_angle + 0.125);
  assert(clock.calls == 9);

  child.resolved = false;
  child.independent_angle = true;
  const auto inherited_position = child.world.position;
  const auto& independent = resolve_world(child, view, clock.source());
  assert(independent.position == inherited_position);
  assert(independent.angle == 0.125);
  assert(clock.calls == 10);
}

}  // namespace

int main() {
  map_rebinding();
  local_sampling();
  composition();
  hierarchy_and_cache();
}

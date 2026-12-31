#include "world/camera_map_owner.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

namespace {

using namespace florr::client::world;

void identity_changes_reset_history_once() {
  CameraMapState state{{}, 2.0f, 0.75f};
  CameraWireAnimationState view{
      {.previous = 10.0f, .target = 3.0f, .timestamp = 123.0, .active = true},
      {.previous = -20.0f, .target = 4.0f, .timestamp = 456.0, .active = true}};
  const auto first = resolve_camera_map(state, {{32769}, 0.5f, false, 0.0, false}, view);
  assert(first.identity_changed && first.reset_renderer_transition);
  assert(view.x.previous == 3.0f && view.y.previous == 4.0f);
  assert(state.zoom_accumulator == 2.25f && first.zoom_target == 1.0f);
  const auto changed = resolve_camera_map(state, {{65537}, 0.5f, false, 0.0, false}, view);
  assert(changed.identity_changed && changed.reset_renderer_transition);
  assert(state.identity == MapIdentity{65537});
  assert(view.x.previous == 3.0f && view.y.previous == 4.0f);
  assert(view.x.timestamp == 123.0 && view.y.timestamp == 456.0);
  assert(view.x.active && view.y.active);
  assert(state.zoom_accumulator == 6.75f);
  const auto repeated = resolve_camera_map(state, {{65537}, 0.5f, false, 0.0, false}, view);
  assert(!repeated.identity_changed && state.zoom_accumulator == 6.75f);
}

void zoom_preserves_pow_and_float_select_order() {
  CameraMapState state{{32769}, 2.0f, 1.0f};
  CameraWireAnimationState view;
  const auto decayed = resolve_camera_map(state, {{32769}, 0.1f, true, 1.0, false}, view);
  assert(state.zoom_multiplier == static_cast<float>(std::pow(1.07, -1.0) * 2.0));
  assert(decayed.zoom_target == 0.1f * state.zoom_multiplier);
  const auto capped = resolve_camera_map(state, {{32769}, 2.0f, false, 0.0, false}, view);
  assert(state.zoom_multiplier == 1.2f / 2.0f);
  assert(capped.zoom_target == 2.0f * (1.2f / 2.0f));
  state.zoom_multiplier = 2.0f;
  (void)resolve_camera_map(state, {{32769}, 0.5f, false, 0.0, true}, view);
  assert(state.zoom_multiplier == 1.0f);
  state.zoom_multiplier = std::numeric_limits<float>::quiet_NaN();
  (void)resolve_camera_map(state, {{32769}, 1.0f, false, 0.0, false}, view);
  assert(std::isnan(state.zoom_multiplier));
  (void)resolve_camera_map(state, {{32769}, 1.0f, false, 0.0, true}, view);
  assert(state.zoom_multiplier == 1.0f);
  (void)resolve_camera_map(state, {{32769}, -0.0f, false, 0.0, false}, view);
  assert(std::isinf(state.zoom_multiplier) && std::signbit(state.zoom_multiplier));
}

void bounds_use_the_original_axis_order() {
  CameraMapBoundsInput input{
      CameraMapResource{{100, 100, 100, 100}, false}, {1920, 1080}, {5000.0f, 6000.0f, 1.0f}};
  auto result = resolve_camera_map_bounds(input);
  assert(result.x == 5000.0f && result.y == 6000.0f);
  input.target = {-100.0f, -100.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 960.0f && result.y == 540.0f);
  input.target = {100000.0f, 100000.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 9040.0f && result.y == 9460.0f);

  input.resource->extents = {1, 1, 1, 1};
  input.target = {-100.0f, -100.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 960.0f && result.y == -100.0f);
  input.target.y = -10000.0f;
  result = resolve_camera_map_bounds(input);
  assert(result.x == 960.0f && result.y == -539.0f);
  input.target = {100000.0f, 100000.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 960.0f && result.y == 540.0f);

  input.resource->extents = {65536, 65536, 65536, 65536};
  input.target = {-100000.0f, -100000.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 960.0f && result.y == -540.0f);
  input.viewport = {std::numeric_limits<std::int32_t>::max(), 1};
  input.target = {4.0f, -8.0f, 1.0f};
  result = resolve_camera_map_bounds(input);
  assert(std::isfinite(result.x) && std::isfinite(result.y));
}

void absent_disabled_and_nonfinite_inputs_remain_observable() {
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  CameraMapBoundsInput input{std::nullopt, {1920, 1080}, {-0.0f, nan, -0.0f}};
  auto result = resolve_camera_map_bounds(input);
  assert(std::bit_cast<std::uint32_t>(result.x) == 0x80000000u);
  assert(std::isnan(result.y));
  assert(std::bit_cast<std::uint32_t>(result.zoom) == 0x80000000u);
  input.resource = CameraMapResource{{100, 100, 100, 100}, true};
  result = resolve_camera_map_bounds(input);
  assert(std::bit_cast<std::uint32_t>(result.x) == 0x80000000u);
  assert(std::isnan(result.y));
  input.resource->bounds_disabled = false;
  input.target.zoom = nan;
  result = resolve_camera_map_bounds(input);
  assert(std::isnan(result.x) && std::isnan(result.y));
  input.target = {0.0f, 0.0f, std::numeric_limits<float>::infinity()};
  result = resolve_camera_map_bounds(input);
  assert(result.x == 0.0f && result.y == 0.0f);
}

}  // namespace

int main() {
  identity_changes_reset_history_once();
  zoom_preserves_pow_and_float_select_order();
  bounds_use_the_original_axis_order();
  absent_disabled_and_nonfinite_inputs_remain_observable();
}

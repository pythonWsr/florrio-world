#include "world/camera_map_owner.hpp"

#include <cmath>

namespace florr::client::world {
namespace {

struct OrderedBounds {
  float lower{};
  float upper{};
};

OrderedBounds order_bounds(float extent) noexcept {
  float other = 0.0f;
  for (;;) {
    const auto previous = extent;
    extent = other;
    other = previous;
    if (!(extent > previous)) {
      return {extent, other};
    }
  }
}

float nonnegative(float value) noexcept {
  if (std::isnan(value)) {
    return value;
  }
  return std::fmax(value, 0.0f);
}

}  // namespace

CameraMapResult resolve_camera_map(CameraMapState& state, const CameraMapInput& input,
                                   CameraWireAnimationState& view) noexcept {
  if (input.profile_zoom_mode) {
    state.zoom_multiplier = static_cast<float>(std::pow(1.07, -input.zoom_decay_seconds) *
                                               static_cast<double>(state.zoom_multiplier));
  }
  const auto cap = 1.2f / input.view_zoom;
  const auto use_floor = input.zoom_limit || state.zoom_multiplier < 1.0f;
  const auto floor_or_existing = use_floor ? 1.0f : state.zoom_multiplier;
  const auto use_cap = cap < floor_or_existing;
  const auto multiplier = use_cap ? cap : floor_or_existing;
  if (use_floor || use_cap) {
    state.zoom_multiplier = multiplier;
  }

  const auto identity_changed = state.identity != input.identity;
  if (identity_changed) {
    state.identity = input.identity;
    view.x.previous = view.x.target;
    view.y.previous = view.y.target;
    state.zoom_accumulator = state.zoom_accumulator * 3.0f;
  }
  return {
      .zoom_target = input.view_zoom * multiplier,
      .identity_changed = identity_changed,
      .reset_renderer_transition = identity_changed,
  };
}

CameraPose resolve_camera_map_bounds(const CameraMapBoundsInput& input) noexcept {
  auto result = input.target;
  if (!input.resource || input.resource->bounds_disabled) {
    return result;
  }

  const auto height = static_cast<float>(input.viewport.height);
  const auto width = static_cast<float>(input.viewport.width);
  const auto height_ratio = height / 1080.0f;
  const auto width_ratio = width / 1920.0f;
  const auto scale = height_ratio > width_ratio ? height_ratio : width_ratio;
  const auto scaled_height = height / scale;
  const auto visible_width = width / scale / result.zoom;
  const auto half_width = visible_width * 0.5f;
  const auto& extents = input.resource->extents;
  const auto map_width = static_cast<float>(extents.extent_x_a * extents.extent_x_b);
  const auto horizontal = order_bounds(map_width - visible_width);
  const auto visible_height = scaled_height / result.zoom;
  const auto map_height = static_cast<float>(extents.extent_y_a * extents.extent_y_b);
  const auto vertical = order_bounds(map_height - visible_height);
  const auto left = nonnegative(result.x + (0.0f - half_width));
  result.x =
      half_width + (horizontal.lower > left ? horizontal.lower
                                            : (horizontal.upper < left ? horizontal.upper : left));

  // Unlike X, the original Y path retains negative lower bounds and does not
  // apply a nonnegative maximum to the target offset.
  const auto half_height = visible_height * 0.5f;
  const auto top = result.y + (0.0f - half_height);
  result.y = half_height + (vertical.lower > top ? vertical.lower
                                                 : (top > vertical.upper ? vertical.upper : top));
  return result;
}

}  // namespace florr::client::world

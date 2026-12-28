#include "world/transform.hpp"

#include <cmath>

namespace florr::client::world {

bool rebind_transform_map(TransformState& transform,
                          std::optional<TransformMapId> desired_map,
                          core::ScalarClock clock) noexcept {
  if (transform.bound_map == desired_map) return false;
  transform.bound_map = desired_map;
  core::snap_pending_transform(transform.animation, clock);
  return true;
}

TransformPoint sample_local_position(TransformState& transform,
                                    const TransformView& view,
                                    core::ScalarClock clock) noexcept {
  rebind_transform_map(transform, view.active_map, clock);
  TransformPoint result{
      core::interpolate_scalar(transform.animation.x, clock),
      core::interpolate_scalar(transform.animation.y, clock),
  };
  if (view.selected == &transform) {
    result.y += view.selected_offset.y;
    result.x += view.selected_offset.x;
  }
  return result;
}

TransformPose compose_world_transform(TransformPoint local, double angle,
                                     const TransformPose& parent,
                                     bool independent_angle) noexcept {
  if (std::abs(parent.angle) >= 0x1p-52) {
    const double cosine = std::cos(parent.angle);
    const double sine = std::sin(parent.angle);
    const double rotated_y = local.x * sine + cosine * local.y;
    local.x = local.x * cosine - sine * local.y;
    local.y = rotated_y;
  }
  return {
      {parent.position.x + local.x, parent.position.y + local.y},
      (independent_angle ? -0.0 : parent.angle) +
          static_cast<double>(static_cast<float>(angle)),
  };
}

const TransformPose& update_world(TransformState& transform,
                                 const TransformView& view,
                                 core::ScalarClock clock) noexcept {
  transform.resolved = true;
  const auto parent =
      transform.parent ? resolve_world(*transform.parent, view, clock)
                       : TransformPose{};
  const auto local = sample_local_position(transform, view, clock);
  transform.world = compose_world_transform(
      local, core::interpolate_angle(transform.animation.angle, clock), parent,
      transform.independent_angle);
  return transform.world;
}

const TransformPose& resolve_world(TransformState& transform,
                                  const TransformView& view,
                                  core::ScalarClock clock) noexcept {
  return transform.resolved ? transform.world
                            : update_world(transform, view, clock);
}

}  // namespace florr::client::world

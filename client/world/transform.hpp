#pragma once

#include "core/scalar_animation.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::world {

struct TransformPoint {
  double x{};
  double y{};

  bool operator==(const TransformPoint&) const = default;
};

struct TransformPose {
  TransformPoint position{};
  double angle{};
};

struct TransformMapId {
  std::uint32_t value{};

  bool operator==(const TransformMapId&) const = default;
};

struct TransformState {
  core::TransformAnimation animation{};
  std::optional<TransformMapId> bound_map{};
  TransformState* parent{};
  bool independent_angle{};
  bool resolved{};
  TransformPose world{};
};

struct TransformView {
  std::optional<TransformMapId> active_map{};
  const TransformState* selected{};
  TransformPoint selected_offset{};
};

bool rebind_transform_map(TransformState& transform,
                          std::optional<TransformMapId> desired_map,
                          core::ScalarClock clock) noexcept;
TransformPoint sample_local_position(TransformState& transform,
                                    const TransformView& view,
                                    core::ScalarClock clock) noexcept;
TransformPose compose_world_transform(TransformPoint local, double angle,
                                     const TransformPose& parent,
                                     bool independent_angle) noexcept;
const TransformPose& update_world(TransformState& transform,
                                 const TransformView& view,
                                 core::ScalarClock clock) noexcept;
const TransformPose& resolve_world(TransformState& transform,
                                  const TransformView& view,
                                  core::ScalarClock clock) noexcept;

}  // namespace florr::client::world

#pragma once

#include "world/camera.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::world {

struct MapIdentity {
  // The full owning entity handle, including its generation.
  std::uint32_t entity_handle{};

  constexpr bool operator==(const MapIdentity&) const noexcept = default;
};

struct MapExtents {
  std::uint32_t extent_x_a{};
  std::uint32_t extent_x_b{};
  std::uint32_t extent_y_a{};
  std::uint32_t extent_y_b{};
};

struct CameraMapState {
  MapIdentity identity{};
  float zoom_multiplier{1.0f};
  float zoom_accumulator{};
};

// Supplied only when a first map-resource component and a first view exist.
// A component with the absent-resource sentinel still supplies its identity.
struct CameraMapInput {
  MapIdentity identity{};
  float view_zoom{1.0f};
  bool profile_zoom_mode{};
  double zoom_decay_seconds{};
  bool zoom_limit{};
};

struct CameraMapResult {
  float zoom_target{};
  bool identity_changed{};
  // The renderer must reset both map-transition latches on this event.
  bool reset_renderer_transition{};
};

// Runs before sampling the view axes. A map replacement retains timestamps,
// targets and active flags, but discards the preceding map's axis history.
[[nodiscard]] CameraMapResult resolve_camera_map(CameraMapState& state, const CameraMapInput& input,
                                                 CameraWireAnimationState& view) noexcept;

struct CameraMapResource {
  MapExtents extents{};
  bool bounds_disabled{};
};

struct CameraMapBoundsInput {
  std::optional<CameraMapResource> resource{};
  CameraViewport viewport{};
  CameraPose target{};
};

// Only adjusts the target center. Follow smoothing and the final visible
// rectangle remain separate stages of the camera pipeline.
[[nodiscard]] CameraPose resolve_camera_map_bounds(const CameraMapBoundsInput& input) noexcept;

}  // namespace florr::client::world

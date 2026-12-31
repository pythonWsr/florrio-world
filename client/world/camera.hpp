#pragma once

#include "core/scalar_animation.hpp"
#include "input/rectangle.hpp"
#include "net/world_view_decode.hpp"

#include <cstdint>

namespace florr::client::world {

struct CameraPose {
  float x{};
  float y{};
  float zoom{};
};

struct CameraViewport {
  std::int32_t width{};
  std::int32_t height{};
};

struct CameraVisibleRectangle {
  float left{};
  float top{};
  float width{};
  float height{};
};

struct CameraWireAnimationState {
  core::FloatScalarAnimation x;
  core::FloatScalarAnimation y;
};

struct CameraWireAnimation {
  // Wire observers run under the snapshot's scoped constant clock; sampling
  // outside decode uses the current world-frame clock.
  explicit CameraWireAnimation(core::ScalarClock clock) noexcept
      : clock_(clock) {}

  [[nodiscard]] net::WorldViewObserver observer() noexcept;
  [[nodiscard]] float x() const noexcept;
  [[nodiscard]] float y() const noexcept;
  [[nodiscard]] const CameraWireAnimationState& state() const noexcept {
    return state_;
  }
  void reset() noexcept;

 private:
  static void on_update(void*, net::WorldViewField,
                        const net::WorldViewState&,
                        net::WorldViewUpdateMode) noexcept;
  void update(net::WorldViewField, const net::WorldViewState&,
              net::WorldViewUpdateMode) noexcept;

  core::ScalarClock clock_{};
  CameraWireAnimationState state_{};
};

struct CameraFollowInput {
  bool followed{};
  float x{};
  float y{};
};

struct CameraFollowState {
  bool following{};
  float x{};
  float y{};
  float blend{1.0f};
};

void advance_camera_follow(CameraFollowState& state,
                           const CameraFollowInput& input,
                           double delta_ms) noexcept;

[[nodiscard]] float camera_canvas_scale(
    const CameraPose& camera, CameraViewport viewport) noexcept;
[[nodiscard]] CameraVisibleRectangle camera_visible_rectangle(
    const CameraPose& camera, CameraViewport viewport) noexcept;
[[nodiscard]] input::Affine camera_to_canvas(
    input::Affine parent, const CameraPose& camera,
    CameraViewport viewport) noexcept;

}  // namespace florr::client::world

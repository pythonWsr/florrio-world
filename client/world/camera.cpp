#include "world/camera.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::world {
namespace {

input::Affine composed(const input::Affine& parent,
                       const input::Affine& local) noexcept {
  const auto [a, b, c, d, left, top] = parent;
  return {
      left * 0.0f + (a * local[0] + c * local[1]),
      top * 0.0f + (b * local[0] + d * local[1]),
      left * 0.0f + (a * local[2] + c * local[3]),
      top * 0.0f + (b * local[2] + d * local[3]),
      left + (a * local[4] + c * local[5]),
      top + (b * local[4] + d * local[5]),
  };
}

input::Affine camera_origin(const input::Affine& parent,
                           const CameraPose& camera) noexcept {
  const auto [a, b, c, d, left, top] = parent;
  return {
      left * 0.0f + (a + c * 0.0f),
      top * 0.0f + (b + d * 0.0f),
      left * 0.0f + (a * 0.0f + c),
      top * 0.0f + (b * 0.0f + d),
      left + (a * -camera.x - c * camera.y),
      top + (b * -camera.x - d * camera.y),
  };
}

}  // namespace

net::WorldViewObserver CameraWireAnimation::observer() noexcept {
  return {.context = this, .on_update = &CameraWireAnimation::on_update};
}

float CameraWireAnimation::x() const noexcept {
  return core::interpolate_float_scalar(state_.x, clock_);
}

float CameraWireAnimation::y() const noexcept {
  return core::interpolate_float_scalar(state_.y, clock_);
}

void CameraWireAnimation::reset() noexcept {
  state_ = {};
}

void CameraWireAnimation::on_update(void* context, net::WorldViewField field,
                                    const net::WorldViewState& state,
                                    net::WorldViewUpdateMode mode) noexcept {
  static_cast<CameraWireAnimation*>(context)->update(field, state, mode);
}

void CameraWireAnimation::update(net::WorldViewField field,
                                 const net::WorldViewState& state,
                                 net::WorldViewUpdateMode mode) noexcept {
  core::FloatScalarAnimation* animation = nullptr;
  float target = 0.0f;
  if (field == net::WorldViewField::camera_x) {
    animation = &state_.x;
    target = state.camera_x;
  } else if (field == net::WorldViewField::camera_y) {
    animation = &state_.y;
    target = state.camera_y;
  } else {
    return;
  }
  if (mode == net::WorldViewUpdateMode::full && !animation->active) {
    animation->previous = target;
  } else {
    animation->previous = core::interpolate_float_scalar(*animation, clock_);
  }
  animation->timestamp = clock_.now();
  animation->target = target;
  animation->active = true;
}

void advance_camera_follow(CameraFollowState& state,
                           const CameraFollowInput& input,
                           double delta_ms) noexcept {
  const auto elapsed = static_cast<double>(static_cast<float>(delta_ms));
  const auto old_blend = static_cast<double>(state.blend);
  if (input.followed) {
    const auto raw = std::expm1(elapsed * -0x1.93630aa0b9d5ap-9);
    const auto amount = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
    auto next = (1.0 - old_blend) * amount + old_blend;
    if (amount > 0.0 && next == old_blend)
      next = std::nextafter(old_blend, 1.0);
    state.blend = static_cast<float>(next);
  } else {
    state.blend = 0.2f;
  }

  const bool newly_following = input.followed && !state.following;
  state.following = input.followed;
  if (newly_following) state.blend = 1.0f;
  const auto blend = static_cast<double>(state.blend);
  double amount = 0.0;
  if (newly_following || blend > 0.99999) {
    amount = 1.0;
  } else {
    amount = -std::expm1(std::log(1.0 - blend) * 0.06 * elapsed);
  }
  amount = amount < 0.0 ? 0.0 : std::min(amount, 1.0);
  const auto previous_x = static_cast<double>(state.x);
  const auto previous_y = static_cast<double>(state.y);
  auto next_x = (static_cast<double>(input.x) - previous_x) * amount +
                previous_x;
  auto next_y = (static_cast<double>(input.y) - previous_y) * amount +
                previous_y;
  if (amount > 0.0 && next_x == previous_x)
    next_x = std::nextafter(previous_x, static_cast<double>(input.x));
  if (amount > 0.0 && next_y == previous_y)
    next_y = std::nextafter(previous_y, static_cast<double>(input.y));
  state.x = static_cast<float>(next_x);
  state.y = static_cast<float>(next_y);
}

float camera_canvas_scale(const CameraPose& camera,
                          CameraViewport viewport) noexcept {
  const auto width_ratio = static_cast<float>(viewport.width) / 1920.0f;
  const auto height_ratio = static_cast<float>(viewport.height) / 1080.0f;
  return camera.zoom *
         (height_ratio > width_ratio ? height_ratio : width_ratio);
}

CameraVisibleRectangle camera_visible_rectangle(
    const CameraPose& camera, CameraViewport viewport) noexcept {
  const auto scale = camera_canvas_scale(camera, viewport);
  const auto half_width =
      static_cast<float>(0.0 - static_cast<double>(viewport.width) * 0.5);
  const auto half_height =
      static_cast<float>(0.0 - static_cast<double>(viewport.height) * 0.5);
  return {
      camera.x + half_width / scale,
      camera.y + half_height / scale,
      static_cast<float>(viewport.width) / scale,
      static_cast<float>(viewport.height) / scale,
  };
}

input::Affine camera_to_canvas(input::Affine parent, const CameraPose& camera,
                               CameraViewport viewport) noexcept {
  const auto half_width =
      static_cast<float>(static_cast<double>(viewport.width) * 0.5);
  const auto half_height =
      static_cast<float>(static_cast<double>(viewport.height) * 0.5);
  parent = composed(parent,
                    {1.0f, 0.0f, 0.0f, 1.0f, half_width, half_height});
  const auto scale = camera_canvas_scale(camera, viewport);
  parent = composed(parent, {scale, 0.0f, 0.0f, scale, 0.0f, 0.0f});
  return camera_origin(parent, camera);
}

}  // namespace florr::client::world

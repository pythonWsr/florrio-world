#include "ui/settings_scroll_input.hpp"

namespace florr::client::ui {

std::optional<input::Point> advance_settings_scroll_capture(
    SettingsScrollCapture& capture, SettingsScrollMotion& motion,
    const SettingsScrollCaptureInput& frame) noexcept {
  if (!frame.sole_active) {
    capture.pointer.reset();
    return std::nullopt;
  }

  const SettingsScrollPointer* pointer = nullptr;
  if (capture.pointer) {
    for (const auto& live : frame.live_pointers) {
      if (live.id == *capture.pointer) {
        pointer = &live;
        break;
      }
    }
  }
  if (!pointer) {
    pointer = &*frame.sole_active;
    capture.pointer = pointer->id;
    capture.previous = pointer->position;
    motion.velocity = {};
  }

  const input::Point movement{
      capture.previous.x - pointer->position.x,
      capture.previous.y - pointer->position.y,
  };
  capture.previous = pointer->position;
  return movement;
}

SettingsScrollContentGeometry settings_scroll_content_geometry(
    input::Point origin, CheckboxExtent viewport,
    const SettingsScrollMotion& motion) noexcept {
  float x = origin.x - motion.displayed.x;
  float y = origin.y - motion.displayed.y;
  const float translated_y = x * 0.0f + y + 0.0f;
  const float translated_x = x + y * 0.0f + 0.0f;
  const float zero_x = translated_x * 0.0f;
  const float zero_y = translated_y * 0.0f;
  const float diagonal = motion.scale + 0.0f;
  const float off_diagonal = motion.scale * 0.0f + 0.0f;
  return {
      .transform = {
          zero_x + diagonal,
          zero_y + off_diagonal,
          zero_x + off_diagonal,
          zero_y + diagonal,
          translated_x,
          translated_y,
      },
      .local_clip = {
          motion.displayed.x / motion.scale,
          motion.displayed.y / motion.scale,
          viewport.width / motion.scale,
          viewport.height / motion.scale,
      },
  };
}

}  // namespace florr::client::ui

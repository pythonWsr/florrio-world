#include "ui/settings_scroll_input.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>

namespace ui = florr::client::ui;
namespace input = florr::client::input;

namespace {

double now(void*) noexcept { return 1000; }

ui::SettingsScrollPointer touch(std::int64_t id, float x, float y) {
  return {{ui::SettingsScrollPointerId::Kind::touch, id}, {x, y}};
}

void capture_lifetime() {
  ui::SettingsScrollCapture capture;
  ui::SettingsScrollMotion motion{.velocity = {12, -15}};
  std::array live{touch(10, 40, 80), touch(20, 50, 90)};
  auto movement = ui::advance_settings_scroll_capture(
      capture, motion, {live[0], live});
  assert(movement && movement->x == 0 && movement->y == 0);
  assert(motion.velocity.x == 0 && motion.velocity.y == 0);
  assert(capture.pointer == live[0].id);

  motion.velocity = {3, 4};
  live[0].position = {35, 110};
  movement = ui::advance_settings_scroll_capture(capture, motion,
                                                 {live[1], live});
  assert(movement && movement->x == 5 && movement->y == -30);
  assert(capture.pointer == live[0].id);
  assert(motion.velocity.x == 3 && motion.velocity.y == 4);

  live[1].position = {80, 120};
  const std::span remaining{live.data() + 1, 1};
  movement = ui::advance_settings_scroll_capture(
      capture, motion, {live[1], remaining});
  assert(movement && movement->x == 0 && movement->y == 0);
  assert(capture.pointer == live[1].id);
  assert(motion.velocity.x == 0 && motion.velocity.y == 0);

  motion.velocity = {6, -8};
  movement = ui::advance_settings_scroll_capture(capture, motion, {});
  assert(!movement && !capture.pointer);
  assert(capture.previous.x == 80 && capture.previous.y == 120);
  assert(motion.velocity.x == 6 && motion.velocity.y == -8);
}

void drag_then_inertia() {
  ui::SettingsScrollCapture capture;
  ui::SettingsScrollMotion motion;
  std::array live{touch(1, 100, 100)};
  for (int frame = 0; frame < 5; ++frame) {
    live[0].position.y -= 10;
    const auto movement = ui::advance_settings_scroll_capture(
        capture, motion, {live[0], live});
    ui::advance_settings_scroll(
        motion, {.viewport = {400, 200},
                 .content = {400, 1200},
                 .elapsed_ms = 16,
                 .touch_physics = true,
                 .current_input = true,
                 .pointer_movement = movement,
                 .clock = {nullptr, now}});
  }
  assert(motion.target.y == 40);
  const auto movement = ui::advance_settings_scroll_capture(capture, motion, {});
  assert(!movement);
  ui::advance_settings_scroll(motion, {.viewport = {400, 200},
                                      .content = {400, 1200},
                                      .elapsed_ms = 16,
                                      .touch_physics = true,
                                      .current_input = true,
                                      .pointer_movement = movement,
                                      .clock = {nullptr, now}});
  assert(motion.target.y > 40);
}

void content_frame() {
  ui::SettingsScrollMotion motion{.displayed = {20, 45}, .scale = 2};
  const auto geometry =
      ui::settings_scroll_content_geometry({10, 30}, {300, 200}, motion);
  assert((geometry.transform == input::Affine{2, 0, 0, 2, -10, -15}));
  assert(geometry.local_clip.left == 10);
  assert(geometry.local_clip.top == 22.5f);
  assert(geometry.local_clip.width == 150);
  assert(geometry.local_clip.height == 100);
  motion.scale = 0;
  const auto zero =
      ui::settings_scroll_content_geometry({10, 30}, {0, 200}, motion);
  assert(std::isinf(zero.local_clip.top));
  assert(std::isnan(zero.local_clip.width));
}

}  // namespace

int main() {
  capture_lifetime();
  drag_then_inertia();
  content_frame();
}

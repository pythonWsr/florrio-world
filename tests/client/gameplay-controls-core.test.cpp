#include "input/gameplay_controls.hpp"

#include <cassert>
#include <cmath>
#include <limits>

using namespace florr::client::input;

namespace {

void press(Keyboard& keyboard, std::uint32_t key) {
  assert(keyboard.dispatch(KeyEvent{NativeKey{key}, true}));
}

}  // namespace

int main() {
  GameplayDeviceState device;
  assert(!gameplay_analog_mode(device));
  assert(gameplay_keyboard_mode(device, true));
  assert(!gameplay_keyboard_mode(device, false));
  device.touch_available = true;
  assert(gameplay_analog_mode(device));
  assert(!gameplay_keyboard_mode(device, true));
  device.mouse_override = true;
  assert(!gameplay_analog_mode(device));
  assert(gameplay_keyboard_mode(device, true));
  device.mobile_detector = true;
  assert(gameplay_analog_mode(device));
  assert(!gameplay_keyboard_mode(device, true));
  device = {};
  device.active_touch_count = -1;
  assert(!gameplay_analog_mode(device));
  assert(gameplay_keyboard_mode(device, true));

  Keyboard keyboard;
  GameplaySamplingContext context;
  assert(!try_sample_gameplay_input(keyboard, context));
  context.connection_ready = true;
  assert(!try_sample_gameplay_input(keyboard, context));
  context.player_view_ready = true;
  context.tutorial_buttons = 2;
  context.actions.mouse_primary = 1;
  context.actions.mouse_secondary = 1;
  assert(try_sample_gameplay_input(keyboard, context)->buttons == 11);
  context.movement.pointer_captured = true;
  assert(gameplay_buttons(keyboard, context) == 8);
  press(keyboard, 44);
  press(keyboard, 229);
  assert(gameplay_buttons(keyboard, context) == 8);
  context.movement.pointer_captured = false;
  context.actions = {};
  assert(gameplay_buttons(keyboard, context) == 11);
  context.ui.modal_open = true;
  assert(gameplay_buttons(keyboard, context) == 8);
  context.device.mobile_detector = true;
  context.actions.active_primary = 1;
  context.actions.active_secondary = 1;
  context.actions.scene_active = true;
  assert(gameplay_buttons(keyboard, context) == 11);
  context.actions.scene_active = false;
  context.actions.fallback_primary = 16;
  assert(gameplay_buttons(keyboard, context) == 24);
  context.settings_initialized = true;
  context.invert_attack = true;
  context.invert_defend = true;
  assert(gameplay_buttons(keyboard, context) == 27);
  context.actions.fallback_secondary = 1;
  assert(gameplay_buttons(keyboard, context) == 24);

  context = {};
  context.extra = {true, true, false, true, false, false, 3, true};
  assert(gameplay_buttons(Keyboard{}, context) == 8);
  context.extra.followed_entity_blocks = true;
  assert(gameplay_buttons(Keyboard{}, context) == 0);
  context.extra.primary_connection_scene_available = false;
  context.extra.fallback_scene_flag = true;
  assert(gameplay_buttons(Keyboard{}, context) == 8);
  context.extra.warp_active = true;
  assert(gameplay_buttons(Keyboard{}, context) == 0);

  keyboard.reset();
  context = {};
  context.settings_initialized = true;
  context.keyboard_movement_setting = true;
  context.movement.entity_present = true;
  context.movement.previous_angle = -0.7f;
  auto sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == -0.7f && sample.distance == 0.0f);
  press(keyboard, 26);
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == std::atan2(-1.0f, 0.0f));
  assert(sample.distance == 1000.0f);
  press(keyboard, 22);
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == -0.7f && sample.distance == 0.0f);
  keyboard.reset();
  press(keyboard, 80);
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == std::atan2(0.0f, -1.0f));
  assert(sample.distance == 1000.0f);
  context.ui.selected_virtual_block = true;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == -0.7f && sample.distance == 0.0f);

  context = {};
  context.movement.entity_present = true;
  context.device.mobile_detector = true;
  context.movement.analog_scene_active = true;
  context.movement.analog_angle = 3.0f;
  context.movement.analog_magnitude = 1.5f;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == 3.0f && sample.distance == 300.0f);
  context.movement.analog_scene_active = false;
  context.movement.fallback_analog_angle = -2.0f;
  context.movement.fallback_analog_magnitude = -1.0f;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == -2.0f && sample.distance == -200.0f);
  context.movement.entity_present = false;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == 0.0f && sample.distance == 0.0f);

  context = {};
  context.movement.entity_present = true;
  context.movement.viewport_width = 1920;
  context.movement.viewport_height = 1080;
  context.movement.pointer_x = 1060;
  context.movement.pointer_y = 540;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == 0.0f && sample.distance == 95.0f);
  context.movement.pointer_captured = true;
  sample = sample_gameplay_input(keyboard, context);
  assert(sample.angle == 0.0f && sample.distance == 0.0f);
  context.movement.pointer_captured = false;
  context.movement.zoom_scale = std::numeric_limits<float>::quiet_NaN();
  sample = sample_gameplay_input(keyboard, context);
  assert(std::isnan(sample.angle) && std::isnan(sample.distance));
}

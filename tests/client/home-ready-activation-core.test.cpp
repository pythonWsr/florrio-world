#include "ui/home_ready_activation.hpp"

#include <cassert>
#include <limits>

namespace input = florr::client::input;
namespace ui = florr::client::ui;

namespace {

void keyboard_activation() {
  for (const auto key : {input::keys::enter, input::keys::keypad_enter,
                         input::keys::return2}) {
    input::Keyboard keyboard;
    ui::ButtonControl stale;
    stale.target.pointer.generation = {12};
    assert(!ui::home_ready_activation(keyboard, true, stale, {13}));
    assert(keyboard.dispatch({key, true}));
    assert(ui::home_ready_activation(keyboard, true, stale, {13}));
    assert(!ui::home_ready_activation(keyboard, false, stale, {13}));
    keyboard.finish_frame();
    assert(!ui::home_ready_activation(keyboard, true, stale, {13}));
    assert(keyboard.dispatch({key, false}));
    assert(!ui::home_ready_activation(keyboard, true, stale, {13}));
  }
  input::Keyboard keyboard;
  ui::ButtonControl control;
  control.target.pointer.generation = {13};
  for (const auto key : {input::keys::c, input::keys::escape,
                         input::NativeKey{44}, input::NativeKey{99}}) {
    assert(keyboard.dispatch({key, true}));
    assert(!ui::home_ready_activation(keyboard, true, control, {13}));
  }
}

void target_activation() {
  const input::Keyboard keyboard;
  for (const auto count : {0u, 1u, std::numeric_limits<unsigned>::max()}) {
    for (const auto released : {false, true}) {
      for (const auto current : {false, true}) {
        ui::ButtonControl control;
        control.target.pointer.generation = {current ? 13u : 12u};
        control.target.pointer.primary_released = released;
        control.target.pointer.released_touches = count;
        assert(ui::home_ready_activation(keyboard, false, control, {13}) ==
               (current && (released || count != 0)));
        control.interaction_registered = true;
        assert(ui::home_ready_activation(keyboard, true, control, {13}) ==
               (current && (released || count != 0)));
      }
    }
  }
  ui::ButtonControl control;
  control.target.pointer.generation = {13};
  control.target.pointer.primary_down = true;
  control.target.pointer.primary_pressed = true;
  control.target.pointer.secondary_pressed = true;
  control.target.pointer.hovered = true;
  control.keyboard_activation_down = true;
  control.target.pointer.active_touches = 2;
  assert(!ui::home_ready_activation(keyboard, true, control, {13}));
}

void sources_are_not_consumed() {
  input::Keyboard keyboard;
  assert(keyboard.dispatch({input::keys::enter, true}));
  const ui::ButtonControl stale;
  assert(ui::home_ready_activation(keyboard, true, stale, {13}));
  assert(ui::home_ready_activation(keyboard, true, stale, {13}));
  assert(keyboard.state(input::keys::enter).pressed);
}

}  // namespace

int main() {
  keyboard_activation();
  target_activation();
  sources_are_not_consumed();
}

#include "ui/home_ready_activation.hpp"

namespace florr::client::ui {

bool home_ready_activation(
    const input::Keyboard& keyboard, bool shortcuts_allowed,
    const ButtonControl& control, input::InputGeneration generation) noexcept {
  if (shortcuts_allowed &&
      (keyboard.state(input::keys::keypad_enter).pressed ||
       keyboard.state(input::keys::enter).pressed ||
       keyboard.state(input::keys::return2).pressed)) {
    return true;
  }
  if (control.target.pointer.generation != generation) return false;
  return control.target.pointer.primary_released ||
         control.released_touch_count() != 0;
}

}  // namespace florr::client::ui

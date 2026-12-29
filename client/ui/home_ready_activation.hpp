#pragma once

#include "input/keyboard.hpp"
#include "ui/button.hpp"

namespace florr::client::ui {

bool home_ready_activation(
    const input::Keyboard& keyboard, bool shortcuts_allowed,
    const ButtonControl& control, input::InputGeneration generation) noexcept;

}  // namespace florr::client::ui

#include "ui/account_controls.hpp"

#include <cstdint>
#include <iostream>

using namespace florr::client;

int main() {
  ui::AccountSupportPinReveal pin;
  char operation;
  while (std::cin >> operation) {
    if (operation == 'P') {
      unsigned provider, present, flags, mode, red, green, blue;
      std::uint32_t generation, current, touches;
      bool mouse, keyboard;
      std::cin >> provider >> present >> flags >> mode >> red >> green >> blue
               >> generation >> current >> mouse >> touches >> keyboard;
      const ui::AccountProviderLinks links{
          bool(flags & 8), bool(flags & 2), bool(flags & 4)};
      const auto kind = provider == 3 ? ui::AccountProvider::passkey
          : provider == 1 ? ui::AccountProvider::discord : ui::AccountProvider::apple;
      const auto presentation = ui::account_provider_presentation(
          kind, {static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
                 static_cast<std::uint8_t>(blue)},
          present ? &links : nullptr, static_cast<core::PasskeyMode>(mode));
      ui::ButtonControl control;
      control.target.pointer.generation = {generation};
      control.target.pointer.primary_released = mouse;
      control.target.pointer.released_touches = touches;
      control.keyboard_activation_down = keyboard;
      std::cout << unsigned(presentation.color[0]) << ' '
                << unsigned(presentation.color[1]) << ' '
                << unsigned(presentation.color[2]) << ' '
                << presentation.interactive << ' ' << presentation.linked_label
                << ' ' << ui::account_provider_released(
                    presentation, control, {current}) << '\n';
    } else if (operation == 'R') {
      pin = {};
    } else if (operation == 'S') {
      bool reached, present, mouse;
      std::uint32_t generation, current, touches;
      std::cin >> reached >> present >> generation >> current >> mouse >> touches;
      const bool previous = pin.revealed();
      ui::ButtonControl control;
      control.target.pointer.generation = {generation};
      control.target.pointer.primary_released = mouse;
      control.target.pointer.released_touches = touches;
      if (reached) pin.after_cell_registered(present, control, {current});
      std::cout << previous << ' ' << pin.revealed() << '\n';
    } else {
      return 1;
    }
  }
}

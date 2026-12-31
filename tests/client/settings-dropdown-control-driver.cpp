#include "ui/settings_dropdown.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>

using namespace florr::client;

double width(void*, std::string_view text, float size) noexcept {
  return static_cast<double>(text.size()) * size * 0.5;
}

int main() {
  render::TextMeasurer measurer({nullptr, width});
  unsigned kind, focus, initialized, expanded, primary, keyboard, current, touch;
  std::uint32_t selected, hover;
  while (std::cin >> kind >> selected >> hover >> initialized >> expanded >>
         primary >> keyboard >> current >> touch >> focus) {
    const auto dropdown = kind == 0 ? ui::SettingsDropdown::realm
        : kind == 1 ? ui::SettingsDropdown::quality : ui::SettingsDropdown::language;
    ui::SettingsDropdownOwner owner(
        measurer, dropdown, {"", "", {"", "", ""}}, selected);
    owner.restore_state({selected, hover, initialized != 0});
    input::InputRegistry registry;
    ui::SettingsDropdownPopupRuntime runtime;
    input::PointerTarget control{.accepts_focus = true};
    input::PointerTarget external{.accepts_focus = true};
    const std::array<input::PointerTarget*, 6> targets{
        nullptr, &control, &runtime.target, &runtime.horizontal_target,
        &runtime.vertical_target, &external};
    for (std::size_t index = 1; index < targets.size(); ++index) {
      targets[index]->id = {static_cast<std::uint32_t>(index)};
      targets[index]->accepts_focus = true;
    }
    unsigned count;
    if (!(std::cin >> count)) return 1;
    for (unsigned index = 0; index < count; ++index) {
      unsigned item;
      if (!(std::cin >> item) || item == 0 || item >= targets.size()) return 2;
      registry.register_target(*targets[item], {});
    }
    const std::array contact{input::TouchEvent{
        input::TouchPhase::begin, {731}, {10, 10}}};
    if (touch)
      registry.register_target(control,
          input::rectangle({1, 0, 0, 1, 0, 0}, 0, 0, 20, 20));
    registry.dispatch_frame({}, touch ? std::span{contact} : std::span<const input::TouchEvent>{});
    // The routing differential covers event production. This fixture supplies
    // the control's already-produced frame state to isolate its consumer.
    control.pointer.generation = registry.generation();
    if (!current) --control.pointer.generation.value;
    control.pointer.primary_pressed = primary != 0;
    control.pointer.keyboard_pressed = keyboard != 0;
    registry.focus_target(targets.at(focus));
    runtime.expanded = expanded != 0;
    owner.advance_control(registry, control, runtime);
    const auto state = owner.state();
    const auto* focused = registry.focused_target();
    std::cout << state.selected << ' ' << state.hover << ' '
              << state.hover_initialized << ' ' << runtime.expanded << ' '
              << (focused ? focused->id.value : 0) << '\n';
  }
  return std::cin.eof() ? 0 : 3;
}

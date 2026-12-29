#include "ui/settings_panel.hpp"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace florr::client;

namespace {

float read_float() {
  std::string value;
  std::cin >> value;
  return std::bit_cast<float>(
      static_cast<std::uint32_t>(std::strtoull(value.c_str(), nullptr, 16)));
}

double read_double() {
  std::string value;
  std::cin >> value;
  return std::bit_cast<double>(std::strtoull(value.c_str(), nullptr, 16));
}

void write_float(float value) {
  std::cout << ' ' << std::hex << std::bit_cast<std::uint32_t>(value) << std::dec;
}

}  // namespace

int main() {
  unsigned operation;
  while (std::cin >> operation) {
    if (operation == 1) {
      ui::SettingsPanelMotion motion{read_double()};
      const float delta = read_float();
      bool open;
      std::cin >> open;
      ui::advance_settings_panel(motion, delta, open);
      std::cout << std::hex << std::bit_cast<std::uint64_t>(motion.alpha)
                << std::dec << ' ' << ui::settings_panel_visible(motion)
                << ' ' << ui::settings_panel_interactive(motion, open) << '\n';
    } else if (operation == 2) {
      ui::SettingsInputFacts facts;
      ui::SettingsInputMode mode;
      bool initialized, touch_controls;
      std::cin >> facts.mobile >> facts.touch_observed
               >> facts.registered_touch_devices >> mode.desktop_controls
               >> initialized >> touch_controls;
      ui::reconcile_settings_input_mode(
          mode, facts, initialized, touch_controls);
      std::cout << mode.desktop_controls;
      for (const auto field : {ui::SettingField::touch_controls,
                               ui::SettingField::keyboard_movement,
                               ui::SettingField::fixed_joystick,
                               ui::SettingField::movement_helper})
        std::cout << ' ' << ui::settings_checkbox_visible(field, facts, mode);
      std::cout << '\n';
    } else if (operation == 3) {
      const ui::SettingsPanelMotion motion{read_double()};
      bool touch;
      std::int32_t width, height;
      std::cin >> touch >> width >> height;
      const float measured_width = read_float();
      const auto placement = ui::place_settings_panel(
          motion, {touch}, {}, width, height, measured_width);
      std::cout << 'p';
      write_float(placement.origin.x);
      write_float(placement.origin.y);
      write_float(placement.constraints.minimum.width);
      write_float(placement.constraints.minimum.height);
      write_float(placement.constraints.maximum.width);
      write_float(placement.constraints.maximum.height);
      std::cout << '\n';
    } else if (operation == 4) {
      const ui::CheckboxConstraints constraints{
          {read_float(), read_float()}, {read_float(), read_float()}};
      const ui::CheckboxSizeRange content{
          {read_float(), read_float()}, {read_float(), read_float()},
          {read_float(), read_float()}};
      const auto inner = ui::settings_standard_content_constraints(constraints);
      const auto size = ui::settings_standard_content_size(content);
      std::cout << 's';
      for (float value : {inner.minimum.width, inner.minimum.height,
                           inner.maximum.width, inner.maximum.height,
                           size.minimum.width, size.minimum.height,
                           size.preferred.width, size.preferred.height,
                           size.maximum.width, size.maximum.height})
        write_float(value);
      std::cout << '\n';
    } else {
      return 1;
    }
  }
}

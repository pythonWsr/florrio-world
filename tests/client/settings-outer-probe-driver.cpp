#include "ui/settings_outer.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>

namespace ui = florr::client::ui;

namespace {

bool read(ui::CheckboxExtent& value) {
  return static_cast<bool>(std::cin >> value.width >> value.height);
}

void write(ui::CheckboxExtent value) {
  for (const auto item : {value.width, value.height})
    std::cout << std::bit_cast<std::uint32_t>(item) << ' ';
}

void write(ui::CheckboxConstraints value) {
  write(value.minimum);
  write(value.maximum);
}

void write(ui::CheckboxSizeRange value) {
  write(value.minimum);
  write(value.preferred);
  write(value.maximum);
}

}  // namespace

int main() {
  ui::SettingsOuterInput input;
  unsigned touch{};
  while (read(input.constraints.minimum)) {
    if (!read(input.constraints.maximum) ||
        !read(input.sizing.reserved_header) ||
        !read(input.sizing.content_floor) || !(std::cin >> touch) ||
        !read(input.content.minimum) || !read(input.content.preferred) ||
        !read(input.content.maximum)) {
      std::cerr << "settings outer probe input parse failure\n";
      return 2;
    }
    input.touch_layout = touch != 0;
    const auto result = ui::measure_settings_outer(input);
    write(result.size);
    write(result.remaining_constraints);
    write(result.content_constraints);
    write(result.adapted_content);
    write(result.selected_content);
    write(result.padded_content);
    std::cout << '\n';
  }
}

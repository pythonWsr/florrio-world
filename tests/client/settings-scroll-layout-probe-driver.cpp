#include "ui/settings_scroll_layout.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

namespace ui = florr::client::ui;

namespace {

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

void write(float value) {
  std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
}

void write(ui::CheckboxConstraints constraints) {
  for (const auto extent : {constraints.minimum, constraints.maximum}) {
    write(extent.width);
    write(extent.height);
  }
}

void write(ui::CheckboxSizeRange size) {
  for (const auto extent : {size.minimum, size.preferred, size.maximum}) {
    write(extent.width);
    write(extent.height);
  }
}

}  // namespace

int main() {
  unsigned tab{};
  while (std::cin >> tab) {
    if (tab > 3) return 1;
    const auto selected = static_cast<ui::SettingsTab>(tab);
    const ui::CheckboxConstraints page{{read_float(), read_float()},
                                       {read_float(), read_float()}};
    const ui::SettingsScrollLayoutStyle style{
        read_float(), read_float(), read_float(), read_float()};
    const ui::CheckboxSizeRange content{{read_float(), read_float()},
                                        {read_float(), read_float()},
                                        {read_float(), read_float()}};
    if (!std::cin) return 1;
    const auto viewport = ui::settings_scroll_view_constraints(selected, page);
    const auto inner = ui::settings_scroll_content_constraints(viewport, style);
    const auto measured =
        ui::measure_settings_scroll_layout(viewport, content, style);
    write(viewport);
    write(inner);
    write(measured.viewport);
    write(measured.padded_content);
    write(ui::settings_scroll_page_size(selected, measured));
    std::cout << '\n';
  }
}

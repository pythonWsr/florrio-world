#include "ui/settings_content.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <utility>

namespace ui = florr::client::ui;

namespace {

bool read(float& value) {
  std::uint32_t bits{};
  if (!(std::cin >> bits)) return false;
  value = std::bit_cast<float>(bits);
  return true;
}

bool read(ui::CheckboxExtent& value) {
  return read(value.width) && read(value.height);
}

bool read(ui::CheckboxConstraints& value) {
  return read(value.minimum) && read(value.maximum);
}

bool read(ui::CheckboxSizeRange& value) {
  return read(value.minimum) && read(value.preferred) && read(value.maximum);
}

bool read(ui::CheckboxTextMetrics& value) {
  return read(value.measured_width) && read(value.font_size) &&
         read(value.outline_ratio);
}

void write(float value) {
  std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
}

void write(ui::CheckboxExtent value) {
  write(value.width);
  write(value.height);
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

struct ContentFixture {
  std::array<std::pair<ui::SettingField, ui::CheckboxTextMetrics>, 15> checkbox{};
  std::array<ui::CheckboxSizeRange, 3> dropdown{};
  ui::CheckboxExtent warning{};
  ui::CheckboxTextMetrics help{};
};

ui::CheckboxTextMetrics checkbox(void* context, ui::SettingField field) noexcept {
  for (const auto& item : static_cast<ContentFixture*>(context)->checkbox)
    if (item.first == field) return item.second;
  __builtin_trap();
}

ui::CheckboxSizeRange dropdown(
    void* context, ui::SettingsDropdown field,
    ui::CheckboxConstraints) noexcept {
  return static_cast<ContentFixture*>(context)->dropdown[
      static_cast<std::size_t>(field)];
}

ui::CheckboxExtent warning(void* context, float) noexcept {
  return static_cast<ContentFixture*>(context)->warning;
}

ui::CheckboxTextMetrics help(void* context) noexcept {
  return static_cast<ContentFixture*>(context)->help;
}

int plain() {
  ui::CheckboxLayoutInput input;
  if (!read(input.constraints) || !read(input.label)) return 2;
  const auto row = ui::measure_settings_plain_checkbox(input);
  write(row.size);
  write(row.label);
  write(row.label_constraints);
  write(row.remaining_constraints);
  return 0;
}

int content() {
  ui::SettingsContentInput input;
  ContentFixture fixture;
  unsigned tab{}, mobile{}, touch{}, desktop{};
  if (!(std::cin >> tab >> mobile >> touch >>
        input.input_facts.registered_touch_devices >> desktop) ||
      !read(input.constraints)) return 2;
  input.tab = static_cast<ui::SettingsTab>(tab);
  input.input_facts.mobile = mobile != 0;
  input.input_facts.touch_observed = touch != 0;
  input.input_mode.desktop_controls = desktop != 0;
  for (auto& item : fixture.dropdown)
    if (!read(item)) return 2;
  if (!read(fixture.warning)) return 2;
  for (auto& item : fixture.checkbox) {
    unsigned field{};
    if (!(std::cin >> field) || !read(item.second)) return 2;
    item.first = static_cast<ui::SettingField>(field);
  }
  if (!read(fixture.help)) return 2;
  const auto result = ui::measure_settings_content_stack(
      input, {&fixture, checkbox, help, dropdown, warning});
  if (!result) return 3;
  write(result->size);
  write(result->remaining_constraints);
  std::cout << result->count << ' ';
  for (const auto& cell : result->content()) {
    std::cout << static_cast<unsigned>(cell.kind) << ' '
              << (cell.field ? static_cast<unsigned>(*cell.field) : 0) << ' '
              << (cell.dropdown ? static_cast<unsigned>(*cell.dropdown) : 3)
              << ' ';
    write(cell.constraints);
    write(cell.size);
    write(cell.label);
    std::cout << cell.help.has_value() << ' ';
    write(cell.help.value_or(ui::CheckboxExtent{}));
  }
  return 0;
}

}  // namespace

int main() {
  unsigned kind{};
  while (std::cin >> kind) {
    const int result = kind == 0 ? plain() : content();
    if (result) {
      std::cerr << "settings content probe input failure\n";
      return result;
    }
    std::cout << '\n';
  }
}

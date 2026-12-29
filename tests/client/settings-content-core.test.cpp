#include "ui/settings_content.hpp"

#include <cassert>
#include <cmath>
#include <limits>

namespace ui = florr::client::ui;

namespace {

ui::CheckboxTextMetrics checkbox(void*, ui::SettingField field) noexcept {
  float width = 100.0f;
  if (field == ui::SettingField::auto_search_petals) width = 288.0f;
  if (field == ui::SettingField::auto_save_loadout) width = 136.0f;
  return {width, 16.0f, 0.12f};
}

ui::CheckboxTextMetrics help(void*) noexcept {
  return {322.0f, 14.0f, 0.12f};
}

ui::CheckboxSizeRange dropdown(
    void*, ui::SettingsDropdown, ui::CheckboxConstraints) noexcept {
  const ui::CheckboxExtent size{150.0f, 22.399999618530273f};
  return {size, size, size};
}

ui::CheckboxExtent warning(void*, float) noexcept {
  return {363.0f, 19.600000381469727f};
}

void plain_checkbox() {
  const auto row = ui::measure_settings_plain_checkbox({
      {{200.0f, 50.0f}, {400.0f, 60.0f}}, {128.0f, 16.0f, 0.12f}});
  assert(row.label == (ui::CheckboxExtent{134.0f, 22.399999618530273f}));
  assert(row.size.minimum == (ui::CheckboxExtent{174.0f, 35.0f}));
  assert(row.size.maximum == row.size.minimum);
  assert(row.label_constraints.minimum == (ui::CheckboxExtent{160.0f, 50.0f}));
  assert(row.remaining_constraints.minimum ==
         (ui::CheckboxExtent{26.0f, 50.0f}));
  const auto large = ui::measure_settings_plain_checkbox({
      {{0.0f, 0.0f}, {1.0f, 1.0f}}, {20.0f, 40.0f, 0.0f}});
  assert(large.size.minimum == (ui::CheckboxExtent{60.0f, 56.0f}));
}

void auto_save() {
  const auto row = ui::measure_settings_auto_save(
      {{365.0f, 100.0f}, {365.0f, 200.0f}},
      {136.0f, 16.0f, 0.12f}, {322.0f, 14.0f, 0.12f});
  assert(row.size.minimum == (ui::CheckboxExtent{368.0f, 42.0f}));
  assert(row.text_constraints.minimum == (ui::CheckboxExtent{325.0f, 100.0f}));
  assert(row.help_constraints.minimum ==
         (ui::CheckboxExtent{325.0f, 77.5999984741211f}));
  assert(row.remaining_constraints.minimum ==
         (ui::CheckboxExtent{0.0f, 100.0f}));
}

void content_stacks() {
  const ui::SettingsContentMeasurers measurers{
      nullptr, checkbox, help, dropdown, warning};
  ui::SettingsContentInput input{
      .tab = ui::SettingsTab::controls,
      .constraints = {{365.0f, 600.0f}, {365.0f, 600.0f}},
      .input_mode = {true},
  };
  auto result = ui::measure_settings_content_stack(input, measurers);
  assert(result && result->count == 12);
  assert(result->size.minimum == (ui::CheckboxExtent{368.0f, 277.0f}));
  assert(result->content().front().field == ui::SettingField::keyboard_movement);
  assert(result->content()[10].field == ui::SettingField::auto_save_loadout);
  assert(result->content()[10].help.has_value());
  assert(result->remaining_constraints.minimum.height == 323.0f);

  input.input_facts.mobile = true;
  result = ui::measure_settings_content_stack(input, measurers);
  assert(result && result->count == 8);
  assert(result->size.minimum == (ui::CheckboxExtent{368.0f, 187.0f}));
  assert(result->content().front().field == ui::SettingField::fixed_joystick);

  input.input_facts = {false, true, 0};
  input.input_mode.desktop_controls = false;
  result = ui::measure_settings_content_stack(input, measurers);
  assert(result && result->count == 10);
  assert(result->size.minimum == (ui::CheckboxExtent{368.0f, 232.0f}));
  assert(result->content().front().field == ui::SettingField::touch_controls);

  input.tab = ui::SettingsTab::game;
  result = ui::measure_settings_content_stack(input, measurers);
  assert(result && result->count == 13);
  assert(result->size.minimum ==
         (ui::CheckboxExtent{363.0f, 284.3999938964844f}));
  assert(result->content()[0].dropdown == ui::SettingsDropdown::language);
  assert(result->content()[3].dropdown == ui::SettingsDropdown::realm);
  assert(result->content()[5].field == ui::SettingField::auto_join_squads);

  input.tab = ui::SettingsTab::graphics;
  result = ui::measure_settings_content_stack(input, measurers);
  assert(result && result->count == 8);
  assert(result->size.minimum ==
         (ui::CheckboxExtent{150.0f, 177.39999389648438f}));
  assert(result->content()[0].dropdown == ui::SettingsDropdown::quality);
  input.tab = ui::SettingsTab::credits;
  assert(!ui::measure_settings_content_stack(input, measurers));
}

void boundary_values() {
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto row = ui::measure_settings_plain_checkbox({
      {{-0.0f, nan}, {nan, -1.0f}}, {nan, nan, 0.12f}});
  assert(row.size.minimum.height == 35.0f);
  assert(std::isnan(row.size.minimum.width));
  assert(row.label_constraints.minimum.width == 0.0f);
  assert(!std::signbit(row.label_constraints.minimum.width));
  assert(std::isnan(row.label_constraints.maximum.width));
}

}  // namespace

int main() {
  plain_checkbox();
  auto_save();
  content_stacks();
  boundary_values();
}

#include "ui/settings_panel.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <set>

using namespace florr::client;

namespace {

void descriptor_inventory() {
  std::set<ui::SettingField> fields;
  for (const auto tab : {ui::SettingsTab::game, ui::SettingsTab::graphics,
                         ui::SettingsTab::controls}) {
    for (const auto& descriptor : ui::settings_content(tab)) {
      assert(!descriptor.translation_key.empty());
      if (!descriptor.field) continue;
      assert(descriptor.kind == ui::SettingsContentKind::checkbox);
      assert(descriptor.font_size == 16.0f);
      assert(fields.insert(*descriptor.field).second);
      bool matching{};
      for (const auto& existing : ui::settings_checkboxes()) {
        if (existing.field != descriptor.field) continue;
        assert(existing.tab == tab);
        assert(existing.translation_key == descriptor.translation_key);
        matching = true;
      }
      assert(matching);
    }
  }
  assert(fields.size() == 15);
  const auto game = ui::settings_content(ui::SettingsTab::game);
  assert(game.size() == 7);
  assert(game[0].dropdown == ui::SettingsDropdown::language);
  assert(game[1].font_size == 14.0f);
  assert(game[2].dropdown == ui::SettingsDropdown::realm);
  assert(game.back().field == ui::SettingField::equip_drops);
  const auto graphics = ui::settings_content(ui::SettingsTab::graphics);
  assert(graphics.size() == 4);
  assert(graphics.front().dropdown == ui::SettingsDropdown::quality);
  const auto controls = ui::settings_content(ui::SettingsTab::controls);
  assert(controls.size() == 9);
  assert(controls[6].field == ui::SettingField::invert_defend);
  assert(controls[8].translation_key == "UI/Settings/AutoSaveLoadout/Help");
  assert(ui::settings_content(ui::SettingsTab::credits).empty());
}

void input_lifetime_and_visibility() {
  for (bool initial : {false, true}) {
    for (bool mobile : {false, true}) {
      for (bool observed : {false, true}) {
        for (const auto devices : {-1, 0, 1}) {
          for (bool touch_controls : {false, true}) {
            const ui::SettingsInputFacts facts{mobile, observed, devices};
            ui::SettingsInputMode mode{initial};
            ui::reconcile_settings_input_mode(mode, facts, false, touch_controls);
            assert(mode.desktop_controls == initial);
            ui::reconcile_settings_input_mode(mode, facts, true, touch_controls);
            const bool available = observed || devices > 0;
            assert(mode.desktop_controls ==
                   (!mobile && (!available || !touch_controls)));
            assert(ui::settings_checkbox_visible(
                       ui::SettingField::touch_controls, facts, mode) ==
                   (!mobile && available));
            assert(ui::settings_checkbox_visible(
                       ui::SettingField::keyboard_movement, facts, mode) ==
                   (!mobile && (mode.desktop_controls || !available)));
            const bool touch =
                mobile || (available && !mode.desktop_controls);
            assert(ui::settings_touch_layout(facts, mode) == touch);
            assert(ui::settings_checkbox_visible(
                       ui::SettingField::fixed_joystick, facts, mode) == touch);
            assert(ui::settings_checkbox_visible(
                       ui::SettingField::movement_helper, facts, mode) == !touch);
            assert(ui::settings_checkbox_visible(
                       ui::SettingField::auto_search_petals, facts, mode) == !touch);
            assert(ui::settings_checkbox_visible(
                ui::SettingField::invert_attack, facts, mode));
          }
        }
      }
    }
  }
}

void panel_motion() {
  ui::SettingsPanelMotion panel{};
  ui::advance_settings_panel(panel, 16.0f, true);
  assert(panel.alpha > 0.0 && panel.alpha < 0.9);
  assert(ui::settings_panel_visible(panel));
  assert(!ui::settings_panel_interactive(panel, true));
  const auto previous = panel.alpha;
  ui::advance_settings_panel(panel, -16.0f, true);
  assert(panel.alpha == previous);
  for (int index = 0; index < 30; ++index)
    ui::advance_settings_panel(panel, 16.0f, true);
  assert(ui::settings_panel_interactive(panel, true));
  assert(!ui::settings_panel_interactive(panel, false));
  ui::advance_settings_panel(panel, 10000.0f, false);
  assert(panel.alpha == 0.0);
  assert(!ui::settings_panel_visible(panel));
  panel.alpha = std::numeric_limits<double>::quiet_NaN();
  assert(ui::settings_panel_visible(panel));
  assert(ui::settings_panel_interactive(panel, true));
  const auto placement =
      ui::place_settings_panel(panel, {}, {}, 640, 360, 420.0f);
  assert(std::isnan(placement.origin.x));
}

void measurement_and_placement() {
  const auto constraints = ui::settings_standard_content_constraints(
      {{100.0f, 10.0f}, {500.0f, 100.0f}});
  assert((constraints.minimum == ui::CheckboxExtent{400.0f, 0.0f}));
  assert((constraints.maximum == ui::CheckboxExtent{400.0f, 80.0f}));
  const auto size = ui::settings_standard_content_size(
      {{200.0f, 3.0f}, {300.0f, 4.0f}, {500.0f, 5.0f}});
  assert((size.minimum == ui::CheckboxExtent{420.0f, 23.0f}));
  assert((size.preferred == ui::CheckboxExtent{420.0f, 24.0f}));
  assert((size.maximum == ui::CheckboxExtent{420.0f, 25.0f}));
  const auto closed =
      ui::place_settings_panel({}, {}, {}, 640, 360, 420.0f);
  assert(closed.origin.x == -470.0f && closed.origin.y == 65.0f);
  assert((closed.constraints.minimum == ui::CheckboxExtent{640.0f, 295.0f}));
  const auto open =
      ui::place_settings_panel({1.0}, {}, {}, 640, 360, 420.0f);
  assert(open.origin.x == 10.0f && open.origin.y == 65.0f);
  const auto touch =
      ui::place_settings_panel({0.5}, {true}, {}, 640, 360, 420.0f);
  assert(touch.origin.x == 0.0f && touch.origin.y == -180.0f);
  assert((touch.constraints.minimum == ui::CheckboxExtent{640.0f, 360.0f}));
  assert(touch.touch_layout);
}

}  // namespace

int main() {
  descriptor_inventory();
  input_lifetime_and_visibility();
  panel_motion();
  measurement_and_placement();
}

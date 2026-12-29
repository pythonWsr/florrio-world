#include "ui/settings_panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace florr::client::ui {
namespace {

constexpr auto checkbox(SettingField field, std::string_view key) noexcept {
  return SettingsContentDescriptor{SettingsContentKind::checkbox, key, 16.0f,
                                   field, {}};
}

constexpr auto dropdown(SettingsDropdown value, std::string_view key) noexcept {
  return SettingsContentDescriptor{SettingsContentKind::dropdown, key, 16.0f,
                                   {}, value};
}

constexpr auto text(std::string_view key) noexcept {
  return SettingsContentDescriptor{SettingsContentKind::text, key, 14.0f, {}, {}};
}

constexpr std::array game{
    dropdown(SettingsDropdown::language, "UI/Settings/Language"),
    text("UI/Settings/Language/Warning"),
    dropdown(SettingsDropdown::realm, "UI/Settings/Realm"),
    checkbox(SettingField::auto_join_squads, "UI/Settings/AutoJoinSquads"),
    checkbox(SettingField::receive_squad_invites,
             "UI/Settings/ReceiveSquadInvites"),
    checkbox(SettingField::hide_other_petals, "UI/Settings/HideOtherPetals"),
    checkbox(SettingField::equip_drops, "UI/Settings/EquipDrops"),
};

constexpr std::array graphics{
    dropdown(SettingsDropdown::quality, "UI/Settings/Quality"),
    checkbox(SettingField::show_damage_numbers, "UI/Settings/ShowDamageNumbers"),
    checkbox(SettingField::screen_shake, "UI/Settings/ScreenShake"),
    checkbox(SettingField::live_icons, "UI/Settings/LiveIcons"),
};

constexpr std::array controls{
    checkbox(SettingField::touch_controls, "UI/Settings/TouchControls"),
    checkbox(SettingField::keyboard_movement, "UI/Settings/KeyboardMovement"),
    checkbox(SettingField::movement_helper, "UI/Settings/MovementHelper"),
    checkbox(SettingField::auto_search_petals, "UI/Settings/AutoSearchPetals"),
    checkbox(SettingField::fixed_joystick, "UI/Settings/FixedJoystick"),
    checkbox(SettingField::invert_attack, "UI/Settings/InvertAttack"),
    checkbox(SettingField::invert_defend, "UI/Settings/InvertDefend"),
    checkbox(SettingField::auto_save_loadout, "UI/Settings/AutoSaveLoadout"),
    text("UI/Settings/AutoSaveLoadout/Help"),
};

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return std::fmax(value, 0.0f);
}

}  // namespace

bool SettingsInputFacts::touch_available() const noexcept {
  return touch_observed || registered_touch_devices > 0;
}

void reconcile_settings_input_mode(SettingsInputMode& mode,
                                   const SettingsInputFacts& facts,
                                   bool profile_initialized,
                                   bool touch_controls) noexcept {
  if (!profile_initialized) return;
  mode.desktop_controls =
      !facts.mobile && (!facts.touch_available() || !touch_controls);
}

bool settings_touch_layout(const SettingsInputFacts& facts,
                           SettingsInputMode mode) noexcept {
  return facts.mobile || (facts.touch_available() && !mode.desktop_controls);
}

bool settings_checkbox_visible(SettingField field,
                               const SettingsInputFacts& facts,
                               SettingsInputMode mode) noexcept {
  switch (field) {
    case SettingField::touch_controls:
      return !facts.mobile && facts.touch_available();
    case SettingField::keyboard_movement:
      return !facts.mobile &&
             (mode.desktop_controls || !facts.touch_available());
    case SettingField::fixed_joystick:
      return settings_touch_layout(facts, mode);
    case SettingField::movement_helper:
    case SettingField::auto_search_petals:
      return !settings_touch_layout(facts, mode);
    default:
      return true;
  }
}

std::span<const SettingsContentDescriptor> settings_content(
    SettingsTab tab) noexcept {
  switch (tab) {
    case SettingsTab::game: return game;
    case SettingsTab::graphics: return graphics;
    case SettingsTab::controls: return controls;
    case SettingsTab::credits: return {};
  }
  return {};
}

void advance_settings_panel(SettingsPanelMotion& motion, float elapsed_ms,
                            bool open) noexcept {
  constexpr double rate_per_ms = -0x1.5ea0304af4705p-6;
  const double target = open ? 1.0 : 0.0;
  const double previous = motion.alpha;
  const double raw = std::expm1(static_cast<double>(elapsed_ms) * rate_per_ms);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = previous + (target - previous) * weight;
  if (weight > 0.0 && next == previous)
    next = std::nextafter(previous, target);
  motion.alpha = next;
}

bool settings_panel_visible(SettingsPanelMotion motion) noexcept {
  return !(motion.alpha < 0.00001);
}

bool settings_panel_interactive(SettingsPanelMotion motion, bool open) noexcept {
  return open && !(motion.alpha < 0.9);
}

SettingsPanelPlacement place_settings_panel(
    SettingsPanelMotion motion, const SettingsInputFacts& facts,
    SettingsInputMode mode, std::int32_t ui_width, std::int32_t ui_height,
    float measured_width) noexcept {
  const double alpha =
      motion.alpha < 0.0 ? 0.0 : std::min(motion.alpha, 1.0);
  const float width = static_cast<float>(ui_width);
  const bool touch_layout = settings_touch_layout(facts, mode);
  if (touch_layout) {
    const float height = static_cast<float>(ui_height);
    return {{0.0f, static_cast<float>(
                       static_cast<double>(-height) * (1.0 - alpha) +
                       alpha * 0.0)},
            {{width, height}, {width, height}}, true};
  }
  const float height = static_cast<float>(
      static_cast<std::int64_t>(ui_height) - 65);
  const float closed_left = -50.0f - measured_width;
  return {{static_cast<float>(
               static_cast<double>(closed_left) * (1.0 - alpha) +
               alpha * 10.0),
           65.0f},
          {{width, height}, {width, height}}, false};
}

CheckboxConstraints settings_standard_content_constraints(
    CheckboxConstraints constraints) noexcept {
  return {{400.0f, nonnegative(constraints.minimum.height + -20.0f)},
          {400.0f, nonnegative(constraints.maximum.height + -20.0f)}};
}

CheckboxSizeRange settings_standard_content_size(
    CheckboxSizeRange content) noexcept {
  return {{420.0f, content.minimum.height + 20.0f},
          {420.0f, content.preferred.height + 20.0f},
          {420.0f, content.maximum.height + 20.0f}};
}

}  // namespace florr::client::ui

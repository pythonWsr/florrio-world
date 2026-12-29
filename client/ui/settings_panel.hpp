#pragma once

#include "ui/checkbox.hpp"
#include "ui/settings.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace florr::client::ui {

struct SettingsInputFacts {
  bool mobile{};
  bool touch_observed{};
  std::int32_t registered_touch_devices{};

  bool touch_available() const noexcept;
};

struct SettingsInputMode {
  bool desktop_controls{};
};

// Before profile initialization the stored branch is deliberately unchanged.
void reconcile_settings_input_mode(SettingsInputMode& mode,
                                   const SettingsInputFacts& facts,
                                   bool profile_initialized,
                                   bool touch_controls) noexcept;

bool settings_touch_layout(const SettingsInputFacts& facts,
                           SettingsInputMode mode) noexcept;
bool settings_checkbox_visible(SettingField field,
                               const SettingsInputFacts& facts,
                               SettingsInputMode mode) noexcept;

enum class SettingsDropdown : std::uint8_t { language, realm, quality };
enum class SettingsContentKind : std::uint8_t { dropdown, text, checkbox };

struct SettingsContentDescriptor {
  SettingsContentKind kind{};
  std::string_view translation_key{};
  float font_size{};
  std::optional<SettingField> field{};
  std::optional<SettingsDropdown> dropdown{};
};

// A construction-order inventory, not the shared wrapper or a layout recipe.
// Credits has no returned inventory until its multiline/link tree is recovered.
std::span<const SettingsContentDescriptor> settings_content(
    SettingsTab tab) noexcept;

struct SettingsPanelMotion {
  double alpha{};
};

void advance_settings_panel(SettingsPanelMotion& motion, float elapsed_ms,
                            bool open) noexcept;
bool settings_panel_visible(SettingsPanelMotion motion) noexcept;
bool settings_panel_interactive(SettingsPanelMotion motion, bool open) noexcept;

struct SettingsPanelPlacement {
  input::Point origin{};
  CheckboxConstraints constraints{};
  bool touch_layout{};
};

SettingsPanelPlacement place_settings_panel(
    SettingsPanelMotion motion, const SettingsInputFacts& facts,
    SettingsInputMode mode, std::int32_t ui_width, std::int32_t ui_height,
    float measured_width) noexcept;

// Game, Graphics and Controls share this fixed-width, ten-pixel inset.
// Credits uses a different measurement path and is intentionally excluded.
CheckboxConstraints settings_standard_content_constraints(
    CheckboxConstraints constraints) noexcept;
CheckboxSizeRange settings_standard_content_size(
    CheckboxSizeRange content) noexcept;

}  // namespace florr::client::ui

#pragma once

#include "ui/settings_panel.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace florr::client::ui {

struct SettingsPlainCheckboxMetrics {
  CheckboxSizeRange size{};
  CheckboxExtent label{};
  CheckboxConstraints label_constraints{};
  CheckboxConstraints remaining_constraints{};
};

SettingsPlainCheckboxMetrics measure_settings_plain_checkbox(
    CheckboxLayoutInput input) noexcept;

struct SettingsAutoSaveMetrics {
  CheckboxSizeRange size{};
  CheckboxExtent label{};
  CheckboxExtent help{};
  CheckboxConstraints text_constraints{};
  CheckboxConstraints help_constraints{};
  CheckboxConstraints remaining_constraints{};
};

SettingsAutoSaveMetrics measure_settings_auto_save(
    CheckboxConstraints constraints, CheckboxTextMetrics label,
    CheckboxTextMetrics help) noexcept;

// Dropdown measurement and multiline wrapping retain their own owners. These
// dependencies are measured at the constraints supplied by this content stack.
struct SettingsContentMeasurers {
  void* context{};
  CheckboxTextMetrics (*checkbox_text)(void*, SettingField) noexcept{};
  CheckboxTextMetrics (*auto_save_help)(void*) noexcept{};
  CheckboxSizeRange (*dropdown)(void*, SettingsDropdown,
                               CheckboxConstraints) noexcept{};
  CheckboxExtent (*language_warning)(void*, float width) noexcept{};
};

enum class SettingsContentCellKind : std::uint8_t {
  dropdown,
  language_warning,
  checkbox,
  gap,
};

struct SettingsContentCell {
  SettingsContentCellKind kind{};
  std::optional<SettingField> field{};
  std::optional<SettingsDropdown> dropdown{};
  CheckboxConstraints constraints{};
  CheckboxSizeRange size{};
  CheckboxExtent label{};
  std::optional<CheckboxExtent> help{};
};

struct SettingsContentMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints remaining_constraints{};
  std::array<SettingsContentCell, 16> cells{};
  std::size_t count{};

  std::span<const SettingsContentCell> content() const noexcept {
    return {cells.data(), count};
  }
};

struct SettingsContentInput {
  SettingsTab tab{};
  CheckboxConstraints constraints{};
  SettingsInputFacts input_facts{};
  SettingsInputMode input_mode{};
};

// Measures the real Game, Graphics or Controls stack before its scroll owner
// and ten-pixel inset. Credits has a different tree and returns nullopt.
std::optional<SettingsContentMetrics> measure_settings_content_stack(
    const SettingsContentInput& input,
    const SettingsContentMeasurers& measurers) noexcept;

}  // namespace florr::client::ui

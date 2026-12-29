#pragma once

#include "ui/checkbox.hpp"

namespace florr::client::ui {

struct SettingsOuterSizing {
  CheckboxExtent reserved_header{};
  CheckboxExtent content_floor{};
};

// The reserved header is captured when the Settings owner constructs its tree.
// It is not recomputed when input mode changes while that owner remains alive.
struct SettingsOuterInput {
  CheckboxConstraints constraints{};
  SettingsOuterSizing sizing{};
  CheckboxSizeRange content{};
  bool touch_layout{};
};

struct SettingsOuterMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints remaining_constraints{};
  CheckboxConstraints content_constraints{};
  CheckboxSizeRange adapted_content{};
  CheckboxSizeRange selected_content{};
  CheckboxSizeRange padded_content{};
};

CheckboxConstraints settings_outer_content_constraints(
    CheckboxConstraints constraints, SettingsOuterSizing sizing) noexcept;

// content must be measured with settings_outer_content_constraints. This is
// the outer layout only; it does not replace any selected tab or scroll owner.
SettingsOuterMetrics measure_settings_outer(
    const SettingsOuterInput& input) noexcept;

}  // namespace florr::client::ui

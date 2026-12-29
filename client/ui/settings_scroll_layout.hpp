#pragma once

#include "ui/settings_panel.hpp"

namespace florr::client::ui {

struct SettingsScrollLayoutStyle {
  float content_scale{1.0f};
  float scrollbar_width{10.0f};
  float scrollbar_padding{15.0f};
  float layout_reserve{10.0f};
};

struct SettingsScrollLayoutMetrics {
  CheckboxSizeRange viewport{};
  CheckboxSizeRange padded_content{};
};

CheckboxConstraints settings_scroll_view_constraints(
    SettingsTab tab, CheckboxConstraints page_constraints) noexcept;

CheckboxConstraints settings_scroll_content_constraints(
    CheckboxConstraints viewport_constraints,
    SettingsScrollLayoutStyle style) noexcept;

SettingsScrollLayoutMetrics measure_settings_scroll_layout(
    CheckboxConstraints viewport_constraints, CheckboxSizeRange content,
    SettingsScrollLayoutStyle style) noexcept;

CheckboxSizeRange settings_scroll_page_size(
    SettingsTab tab, const SettingsScrollLayoutMetrics& metrics) noexcept;

struct SettingsScrollContentMeasurer {
  void* context{};
  CheckboxSizeRange (*measure)(void*, CheckboxConstraints) noexcept{};
};

struct SettingsScrollPageMetrics {
  CheckboxConstraints viewport_constraints{};
  CheckboxConstraints content_constraints{};
  CheckboxSizeRange content{};
  SettingsScrollLayoutMetrics scroll{};
  CheckboxSizeRange size{};
};

// The parent invalidates the selected page before each visible frame.
// Repeated measurements within that frame share the complete envelope.
class SettingsScrollPageLayout {
 public:
  explicit SettingsScrollPageLayout(SettingsTab tab) noexcept : tab_(tab) {}

  void invalidate() noexcept { valid_ = false; }
  const SettingsScrollPageMetrics& measure(
      CheckboxConstraints constraints, SettingsScrollLayoutStyle style,
      SettingsScrollContentMeasurer content) noexcept;

 private:
  SettingsTab tab_;
  bool valid_{};
  SettingsScrollPageMetrics metrics_{};
};

}  // namespace florr::client::ui

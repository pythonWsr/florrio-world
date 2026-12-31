#pragma once

#include "ui/checkbox.hpp"

namespace florr::client::ui {

struct AccountHeaderMetrics {
  CheckboxSizeRange size;
  CheckboxConstraints inner_constraints;
  CheckboxSizeRange row;
  CheckboxSizeRange title;
  CheckboxSizeRange close;
};

AccountHeaderMetrics measure_account_header(
    CheckboxConstraints constraints, CheckboxTextMetrics title,
    bool touch_layout) noexcept;

struct AccountPanelMetrics {
  CheckboxSizeRange size;
  CheckboxConstraints constraints;
  CheckboxConstraints content_constraints;
  CheckboxSizeRange header;
  CheckboxSizeRange content;
};

CheckboxConstraints account_panel_content_constraints(
    CheckboxConstraints constraints, CheckboxExtent reserved_header) noexcept;

// The caller supplies the constructor-captured header and the independently
// measured padded Account content. Touch layout adapts only that content view.
AccountPanelMetrics measure_account_panel(
    CheckboxConstraints constraints, CheckboxExtent reserved_header,
    CheckboxSizeRange content, bool touch_layout) noexcept;

struct AccountPanelMotion {
  float alpha{};
};

void advance_account_panel(AccountPanelMotion& motion, float elapsed_ms,
                           bool open) noexcept;
bool account_panel_visible(AccountPanelMotion motion) noexcept;
bool account_panel_interactive(AccountPanelMotion motion, bool open) noexcept;

struct AccountPanelPlacement {
  input::Point origin;
  CheckboxConstraints constraints;
};

AccountPanelPlacement place_account_panel(
    AccountPanelMotion motion, bool touch_layout, std::int32_t ui_width,
    std::int32_t ui_height, float measured_width) noexcept;

}  // namespace florr::client::ui

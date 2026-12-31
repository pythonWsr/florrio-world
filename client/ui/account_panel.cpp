#include "ui/account_panel.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  return std::isnan(value) ? value : value > 0.0f ? value : 0.0f;
}

float positive(float value) noexcept {
  return value > 0.0f ? value : 0.0f;
}

float greater(float left, float right) noexcept {
  return left > right ? left : right;
}

CheckboxExtent padded(CheckboxExtent extent) noexcept {
  return {extent.width + 20.0f, extent.height + 20.0f};
}

}  // namespace

AccountHeaderMetrics measure_account_header(
    CheckboxConstraints constraints, CheckboxTextMetrics title,
    bool touch_layout) noexcept {
  AccountHeaderMetrics result;
  result.inner_constraints = {
      {nonnegative(constraints.minimum.width + -20.0f),
       nonnegative(constraints.minimum.height + -20.0f)},
      {nonnegative(constraints.maximum.width + -20.0f),
       nonnegative(constraints.maximum.height + -20.0f)}};
  const auto extent = measure_checkbox_text(title);
  const auto inner = result.inner_constraints;
  const float side = touch_layout ? 50.0f : 25.0f;
  result.title = {{inner.minimum.width, extent.height},
                  {greater(extent.width, inner.minimum.width), extent.height},
                  {inner.maximum.width, extent.height}};
  result.close = {
      {nonnegative(inner.minimum.width + -8.0f) + 8.0f, side + 0.0f},
      {side + 8.0f, side + 0.0f},
      {nonnegative(inner.maximum.width + -8.0f) + 8.0f, side + 0.0f}};
  const float height = greater(side + 0.0f, positive(extent.height));
  result.row = {
      {greater(result.close.minimum.width, positive(inner.minimum.width)), height},
      {greater(side + 8.0f,
               positive(greater(extent.width, inner.minimum.width))), height},
      {greater(result.close.maximum.width, positive(inner.maximum.width)), height}};
  result.size = {padded(result.row.minimum), padded(result.row.preferred),
                 padded(result.row.maximum)};
  return result;
}

CheckboxConstraints account_panel_content_constraints(
    CheckboxConstraints constraints, CheckboxExtent reserved_header) noexcept {
  constraints.minimum.height =
      nonnegative(constraints.minimum.height - reserved_header.height);
  constraints.maximum.height =
      nonnegative(constraints.maximum.height - reserved_header.height);
  return constraints;
}

AccountPanelMetrics measure_account_panel(
    CheckboxConstraints constraints, CheckboxExtent reserved_header,
    CheckboxSizeRange content, bool touch_layout) noexcept {
  AccountPanelMetrics result;
  result.constraints = constraints;
  result.content_constraints =
      account_panel_content_constraints(constraints, reserved_header);
  result.header = {reserved_header, reserved_header, reserved_header};
  if (touch_layout) {
    content.minimum.width = result.content_constraints.minimum.width;
    content.minimum.height = result.content_constraints.minimum.height;
    content.preferred.width =
        greater(content.preferred.width, content.minimum.width);
    content.preferred.height = greater(
        content.preferred.height, result.content_constraints.minimum.height);
    content.maximum.width = result.content_constraints.maximum.width;
    content.maximum.height = result.content_constraints.maximum.height;
  }
  result.content = content;
  const auto combine = [reserved_header](CheckboxExtent child) noexcept {
    return CheckboxExtent{
        greater(child.width, positive(reserved_header.width)),
        (reserved_header.height + 0.0f) + child.height};
  };
  result.size = {combine(content.minimum), combine(content.preferred),
                 combine(content.maximum)};
  return result;
}

void advance_account_panel(AccountPanelMotion& motion, float elapsed_ms,
                           bool open) noexcept {
  const double target = open ? 1.0 : 0.0;
  const double previous = static_cast<double>(motion.alpha);
  const double raw = std::expm1(
      static_cast<double>(elapsed_ms) * -0x1.5ea0304af4705p-6);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (target - previous) * weight + previous;
  if (weight > 0.0 && next == previous)
    next = std::nextafter(previous, target);
  motion.alpha = static_cast<float>(next);
}

bool account_panel_visible(AccountPanelMotion motion) noexcept {
  return !(static_cast<double>(motion.alpha) < 0.00001);
}

bool account_panel_interactive(AccountPanelMotion motion, bool open) noexcept {
  return open && !(static_cast<double>(motion.alpha) < 0.9);
}

AccountPanelPlacement place_account_panel(
    AccountPanelMotion motion, bool touch_layout, std::int32_t ui_width,
    std::int32_t ui_height, float measured_width) noexcept {
  const double alpha = motion.alpha < 0.0f
      ? 0.0 : std::min(static_cast<double>(motion.alpha), 1.0);
  const float width = static_cast<float>(ui_width);
  if (touch_layout) {
    const float height = static_cast<float>(ui_height);
    const float closed_top =
        static_cast<float>(-static_cast<std::int64_t>(ui_height));
    return {{0.0f, static_cast<float>(
                       static_cast<double>(closed_top) * (1.0 - alpha) +
                       alpha * 0.0)},
            {{width, height}, {width, height}}};
  }
  const float height = static_cast<float>(
      static_cast<std::int64_t>(ui_height) - 65);
  const float closed_left = -50.0f - measured_width;
  return {{static_cast<float>(
               static_cast<double>(closed_left) * (1.0 - alpha) +
               alpha * 10.0),
           65.0f},
          {{width, height}, {width, height}}};
}

}  // namespace florr::client::ui

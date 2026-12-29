#include "ui/settings_scroll_layout.hpp"

#include <cmath>
#include <limits>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

float scrollbar_reserve(SettingsScrollLayoutStyle style) noexcept {
  const float half = style.scrollbar_width * 0.5f;
  return style.layout_reserve + (half + (half + style.scrollbar_padding));
}

float bounded(float value, float constraint) noexcept {
  float lower = 0.0f;
  float upper = constraint;
  if (lower > upper) {
    lower = constraint;
    upper = 0.0f;
  }
  return lower > value ? lower : value > upper ? upper : value;
}

CheckboxExtent padded(CheckboxExtent extent, float width) noexcept {
  return {extent.width + width, extent.height};
}

CheckboxExtent page_inset(CheckboxExtent extent) noexcept {
  return {extent.width + 20.0f, extent.height + 20.0f};
}

}  // namespace

CheckboxConstraints settings_scroll_view_constraints(
    SettingsTab tab, CheckboxConstraints constraints) noexcept {
  if (tab != SettingsTab::credits)
    return settings_standard_content_constraints(constraints);
  constraints.minimum.height = nonnegative(constraints.minimum.height + -20.0f);
  constraints.maximum.height = nonnegative(constraints.maximum.height + -20.0f);
  constraints.minimum.width = nonnegative(constraints.minimum.width + -20.0f);
  constraints.maximum.width = nonnegative(constraints.maximum.width + -20.0f);
  return constraints;
}

CheckboxConstraints settings_scroll_content_constraints(
    CheckboxConstraints constraints, SettingsScrollLayoutStyle style) noexcept {
  const float infinity = std::numeric_limits<float>::infinity();
  if (!(style.content_scale >= 0.0f))
    return {{infinity, infinity}, {infinity, infinity}};
  const float reserve = scrollbar_reserve(style);
  return {{style.content_scale * (constraints.minimum.width - reserve), infinity},
          {style.content_scale * (constraints.maximum.width - reserve), infinity}};
}

SettingsScrollLayoutMetrics measure_settings_scroll_layout(
    CheckboxConstraints constraints, CheckboxSizeRange content,
    SettingsScrollLayoutStyle style) noexcept {
  if (style.content_scale >= 0.0f) {
    const float reserve = scrollbar_reserve(style);
    content.minimum = padded(content.minimum, reserve);
    content.preferred = padded(content.preferred, reserve);
    content.maximum = padded(content.maximum, reserve);
  }
  return {
      .viewport = {
          {bounded(content.minimum.width, constraints.minimum.width),
           bounded(content.minimum.height, constraints.minimum.height)},
          {},
          {bounded(content.maximum.width, constraints.maximum.width),
           bounded(content.maximum.height, constraints.maximum.height)}},
      .padded_content = content,
  };
}

CheckboxSizeRange settings_scroll_page_size(
    SettingsTab tab, const SettingsScrollLayoutMetrics& metrics) noexcept {
  if (tab != SettingsTab::credits)
    return settings_standard_content_size(metrics.viewport);
  auto result = metrics.viewport;
  result.minimum = page_inset(result.minimum);
  result.preferred = page_inset(result.preferred);
  result.maximum = page_inset(result.maximum);
  return result;
}

const SettingsScrollPageMetrics& SettingsScrollPageLayout::measure(
    CheckboxConstraints constraints, SettingsScrollLayoutStyle style,
    SettingsScrollContentMeasurer content) noexcept {
  if (valid_) return metrics_;
  metrics_.viewport_constraints =
      settings_scroll_view_constraints(tab_, constraints);
  metrics_.content_constraints =
      settings_scroll_content_constraints(metrics_.viewport_constraints, style);
  metrics_.content = content.measure(content.context, metrics_.content_constraints);
  metrics_.scroll = measure_settings_scroll_layout(
      metrics_.viewport_constraints, metrics_.content, style);
  metrics_.size = settings_scroll_page_size(tab_, metrics_.scroll);
  valid_ = true;
  return metrics_;
}

}  // namespace florr::client::ui

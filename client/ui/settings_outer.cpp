#include "ui/settings_outer.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  if (value == 0.0f) return 0.0f;
  return value > 0.0f ? value : 0.0f;
}

float greater(float first, float second) noexcept {
  return first > second ? first : second;
}

CheckboxConstraints remaining(CheckboxConstraints constraints,
                              SettingsOuterSizing sizing) noexcept {
  constraints.minimum.height =
      nonnegative(constraints.minimum.height - sizing.reserved_header.height);
  constraints.maximum.height =
      nonnegative(constraints.maximum.height - sizing.reserved_header.height);
  return constraints;
}

CheckboxExtent floor_extent(CheckboxExtent value,
                            CheckboxExtent floor) noexcept {
  const float width = value.width > 0.0f ? value.width : 0.0f;
  const float height = value.height > 0.0f ? value.height : 0.0f;
  return {greater(floor.width, width),
          height < floor.height ? floor.height : height};
}

CheckboxExtent padded(CheckboxExtent value) noexcept {
  return {value.width + 6.0f, value.height + 6.0f};
}

CheckboxExtent stack(CheckboxExtent header, CheckboxExtent content) noexcept {
  return {greater(content.width, greater(header.width, 0.0f)),
          content.height + (header.height + 0.0f)};
}

}  // namespace

CheckboxConstraints settings_outer_content_constraints(
    CheckboxConstraints constraints, SettingsOuterSizing sizing) noexcept {
  constraints = remaining(constraints, sizing);
  constraints.minimum.width = nonnegative(constraints.minimum.width + -6.0f);
  constraints.minimum.height = nonnegative(constraints.minimum.height + -6.0f);
  constraints.maximum.width = nonnegative(constraints.maximum.width + -6.0f);
  constraints.maximum.height = nonnegative(constraints.maximum.height + -6.0f);
  return constraints;
}

SettingsOuterMetrics measure_settings_outer(
    const SettingsOuterInput& input) noexcept {
  SettingsOuterMetrics result;
  result.remaining_constraints = remaining(input.constraints, input.sizing);
  result.content_constraints =
      settings_outer_content_constraints(input.constraints, input.sizing);
  result.adapted_content = input.content;
  if (input.touch_layout) {
    result.adapted_content.minimum = result.content_constraints.minimum;
    result.adapted_content.maximum = result.content_constraints.maximum;
    result.adapted_content.preferred = {
        input.content.preferred.width < result.content_constraints.minimum.width
            ? result.content_constraints.minimum.width : input.content.preferred.width,
        input.content.preferred.height < result.content_constraints.minimum.height
            ? result.content_constraints.minimum.height : input.content.preferred.height,
    };
  }
  result.selected_content = {
      floor_extent(result.adapted_content.minimum, input.sizing.content_floor),
      floor_extent(result.adapted_content.preferred, input.sizing.content_floor),
      floor_extent(result.adapted_content.maximum, input.sizing.content_floor),
  };
  result.padded_content = {
      padded(result.selected_content.minimum),
      padded(result.selected_content.preferred),
      padded(result.selected_content.maximum),
  };
  result.size = {
      stack(input.sizing.reserved_header, result.padded_content.minimum),
      stack(input.sizing.reserved_header, result.padded_content.preferred),
      stack(input.sizing.reserved_header, result.padded_content.maximum),
  };
  return result;
}

}  // namespace florr::client::ui

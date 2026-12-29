#include "home_ready_layout.hpp"

#include <cmath>

namespace florr::client::ui {

namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

CheckboxConstraints inset_width(CheckboxConstraints constraints,
                                float width) noexcept {
  constraints.minimum.width = nonnegative(constraints.minimum.width - width);
  constraints.maximum.width = nonnegative(constraints.maximum.width - width);
  return constraints;
}

CheckboxConstraints inset_height(CheckboxConstraints constraints,
                                 float minimum, float maximum) noexcept {
  constraints.minimum.height =
      nonnegative(constraints.minimum.height - minimum);
  constraints.maximum.height =
      nonnegative(constraints.maximum.height - maximum);
  return constraints;
}

HomeReadyMeasuredChild measure_child(HomeReadyChildMeasure child,
                                     CheckboxConstraints constraints) noexcept {
  const auto measured = child.measure
      ? child.measure(child.context, constraints)
      : std::nullopt;
  return {constraints, measured.value_or(CheckboxSizeRange{}),
          measured.has_value()};
}

float row_width(float primary, float biome, float locked, float guest,
                bool maximum) noexcept {
  auto result = primary > 0.0f ? primary : 0.0f;
  if (result < biome) result = biome;
  if (maximum ? result < locked : locked > result) result = locked;
  if (result < guest) result = guest;
  return result;
}

float row_height(float primary, float biome, float locked, float guest) noexcept {
  return primary + 50.0f + 30.0f + biome + locked + guest;
}

CheckboxExtent text_extent(CheckboxTextMetrics text) noexcept {
  auto extent = measure_checkbox_text(text);
  extent.width = extent.width > 0.0f ? extent.width : 0.0f;
  return extent;
}

}  // namespace

HomeReadyPrimaryMetrics measure_home_ready_primary(
    const HomeReadyPrimaryInput& input) noexcept {
  auto text = input.nickname;
  text.font_size = 32.0f;
  const auto nickname = measure_checkbox_text(text);
  const auto nickname_constraints =
      inset_width(input.constraints, 50.0f);
  const auto gap_constraints =
      inset_width(nickname_constraints, nickname.width);
  const auto toggle_constraints = inset_width(gap_constraints, 15.0f);
  const auto nickname_height =
      nickname.height > 0.0f ? nickname.height : 0.0f;
  const auto height = input.toggle.height > nickname_height
      ? input.toggle.height
      : nickname_height;
  const CheckboxExtent size{
      input.toggle.width + nickname.width + 50.0f + 15.0f, height};
  return {
      .size = {size, size, size},
      .nickname = nickname,
      .toggle = input.toggle,
      .spacer_constraints = input.constraints,
      .nickname_constraints = nickname_constraints,
      .gap_constraints = gap_constraints,
      .toggle_constraints = toggle_constraints,
  };
}

HomeReadyLayoutMetrics measure_home_ready_layout(
    const HomeReadyLayoutInput& input) noexcept {
  HomeReadyLayoutMetrics result;
  result.top_spacer_constraints = input.constraints;
  result.primary_constraints =
      inset_height(input.constraints, 50.0f, 50.0f);
  result.primary = measure_home_ready_primary({
      result.primary_constraints, input.nickname, input.toggle});
  result.gap_constraints = inset_height(
      result.primary_constraints, result.primary.size.minimum.height,
      result.primary.size.maximum.height);
  auto remaining = inset_height(result.gap_constraints, 30.0f, 30.0f);
  result.biome = measure_child(input.biome, remaining);
  remaining = inset_height(remaining, result.biome.size.minimum.height,
                           result.biome.size.maximum.height);
  result.locked = measure_child(input.locked, remaining);
  remaining = inset_height(remaining, result.locked.size.minimum.height,
                           result.locked.size.maximum.height);
  result.guest = measure_child(input.guest, remaining);

  const auto extent = [&](CheckboxExtent primary, CheckboxExtent biome,
                          CheckboxExtent locked, CheckboxExtent guest,
                          bool maximum) noexcept {
    return CheckboxExtent{
        row_width(primary.width, biome.width, locked.width, guest.width, maximum),
        row_height(primary.height, biome.height, locked.height, guest.height)};
  };
  result.size = {
      extent(result.primary.size.minimum, result.biome.size.minimum,
             result.locked.size.minimum, result.guest.size.minimum, false),
      extent(result.primary.size.preferred, result.biome.size.preferred,
             result.locked.size.preferred, result.guest.size.preferred, false),
      extent(result.primary.size.maximum, result.biome.size.maximum,
             result.locked.size.maximum, result.guest.size.maximum, true),
  };
  return result;
}

CheckboxSizeRange measure_home_ready_locked_text(
    CheckboxTextMetrics text) noexcept {
  auto extent = text_extent(text);
  extent.height += 0.0f;
  return {extent, extent, extent};
}

CheckboxSizeRange measure_home_ready_guest_text(
    CheckboxTextMetrics text) noexcept {
  auto extent = text_extent(text);
  extent.height = 20.0f + extent.height;
  return {extent, extent, extent};
}

HomeReadyLayoutPlacement arrange_home_ready_layout(
    const HomeReadyLayoutMetrics& metrics, input::Point origin) noexcept {
  const auto centered = [&](CheckboxExtent extent, float top) noexcept {
    return HomeReadyPlacedChild{
        {origin.x + metrics.size.minimum.width * 0.5f -
             extent.width * 0.5f,
         top},
        extent};
  };
  HomeReadyLayoutPlacement result;
  result.primary = centered(metrics.primary.size.minimum, origin.y + 50.0f);
  const auto& primary = result.primary;
  const auto primary_cell = [&](float left, CheckboxExtent extent) noexcept {
    return HomeReadyPlacedChild{
        {primary.origin.x + left,
         primary.origin.y + primary.extent.height * 0.5f -
             extent.height * 0.5f},
        extent};
  };
  result.nickname = primary_cell(50.0f, metrics.primary.nickname);
  result.toggle = primary_cell(
      50.0f + metrics.primary.nickname.width + 15.0f,
      metrics.primary.toggle);
  const float biome_top = primary.origin.y + primary.extent.height + 30.0f;
  result.biome = centered(metrics.biome.size.minimum, biome_top);
  result.locked = centered(
      metrics.locked.size.minimum,
      result.biome.origin.y + result.biome.extent.height);
  result.guest = centered(
      metrics.guest.size.minimum,
      result.locked.origin.y + result.locked.extent.height);
  return result;
}

}  // namespace florr::client::ui

#include "ui/settings_content.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

float greater(float first, float second) noexcept {
  return first > second ? first : second;
}

CheckboxConstraints subtract_width(CheckboxConstraints constraints,
                                   float width) noexcept {
  constraints.minimum.width = nonnegative(constraints.minimum.width - width);
  constraints.maximum.width = nonnegative(constraints.maximum.width - width);
  return constraints;
}

CheckboxConstraints subtract_height(CheckboxConstraints constraints,
                                    CheckboxSizeRange size) noexcept {
  constraints.minimum.height =
      nonnegative(constraints.minimum.height - size.minimum.height);
  constraints.maximum.height =
      nonnegative(constraints.maximum.height - size.maximum.height);
  return constraints;
}

CheckboxSizeRange fixed(CheckboxExtent extent) noexcept {
  return {extent, extent, extent};
}

CheckboxExtent vertical(CheckboxExtent current,
                        CheckboxExtent child) noexcept {
  return {greater(child.width, current.width), child.height + current.height};
}

CheckboxExtent gap(CheckboxExtent current, float height) noexcept {
  if (std::isnan(current.width)) return {current.width, current.height + height};
  return {current.width > 0.0f ? current.width : 0.0f,
          current.height + height};
}

class ContentStack {
 public:
  ContentStack(CheckboxConstraints constraints,
               const SettingsContentMeasurers& measurers) noexcept
      : measurers_(measurers) {
    metrics_.remaining_constraints = constraints;
  }

  CheckboxSizeRange checkbox(SettingField field) noexcept {
    const auto constraints = metrics_.remaining_constraints;
    const auto label = measurers_.checkbox_text(measurers_.context, field);
    if (field == SettingField::auto_save_loadout) {
      const auto help = measurers_.auto_save_help(measurers_.context);
      const auto row = measure_settings_auto_save(constraints, label, help);
      append({SettingsContentCellKind::checkbox, field, {}, constraints,
              row.size, row.label, row.help});
      return row.size;
    }
    const auto row = measure_settings_plain_checkbox({constraints, label});
    append({SettingsContentCellKind::checkbox, field, {}, constraints,
            row.size, row.label, {}});
    return row.size;
  }

  void dropdown(SettingsDropdown kind) noexcept {
    const auto constraints = metrics_.remaining_constraints;
    append({SettingsContentCellKind::dropdown, {}, kind, constraints,
            measurers_.dropdown(measurers_.context, kind, constraints), {}, {}});
  }

  void warning() noexcept {
    const auto constraints = metrics_.remaining_constraints;
    const auto size = measurers_.language_warning(
        measurers_.context, constraints.minimum.width);
    append({SettingsContentCellKind::language_warning, {}, {}, constraints,
            fixed(size), {}, {}});
  }

  void append_gap(float height) noexcept {
    append({SettingsContentCellKind::gap, {}, {},
            metrics_.remaining_constraints, fixed({0.0f, height}), {}, {}});
  }

  SettingsContentMetrics finish() const noexcept { return metrics_; }

 private:
  void append(SettingsContentCell cell) noexcept {
    if (metrics_.count == metrics_.cells.size()) __builtin_trap();
    metrics_.cells[metrics_.count++] = cell;
    if (cell.kind == SettingsContentCellKind::gap) {
      metrics_.size = {
          gap(metrics_.size.minimum, cell.size.minimum.height),
          gap(metrics_.size.preferred, cell.size.preferred.height),
          gap(metrics_.size.maximum, cell.size.maximum.height),
      };
    } else {
      metrics_.size = {
          vertical(metrics_.size.minimum, cell.size.minimum),
          vertical(metrics_.size.preferred, cell.size.preferred),
          vertical(metrics_.size.maximum, cell.size.maximum),
      };
    }
    metrics_.remaining_constraints =
        subtract_height(metrics_.remaining_constraints, cell.size);
  }

  const SettingsContentMeasurers& measurers_;
  SettingsContentMetrics metrics_{};
};

CheckboxExtent controls_extent(
    CheckboxExtent touch, CheckboxExtent keyboard, CheckboxExtent movement,
    CheckboxExtent attack, CheckboxExtent defend, CheckboxExtent auto_save) noexcept {
  float width = greater(touch.width, 0.0f);
  width = width < keyboard.width ? keyboard.width : width;
  width = width < movement.width ? movement.width : width;
  width = width < attack.width ? attack.width : width;
  width = nonnegative(width);
  width = width < defend.width ? defend.width : width;
  width = nonnegative(width);
  width = width < auto_save.width ? auto_save.width : width;
  width = nonnegative(width);
  return {width, auto_save.height + touch.height + 0.0f + keyboard.height +
                     movement.height + attack.height + 10.0f +
                     defend.height + 10.0f + 10.0f};
}

CheckboxSizeRange with_trailing_gap(CheckboxSizeRange row) noexcept {
  return {gap(row.minimum, 10.0f), gap(row.preferred, 10.0f),
          gap(row.maximum, 10.0f)};
}

}  // namespace

SettingsPlainCheckboxMetrics measure_settings_plain_checkbox(
    CheckboxLayoutInput input) noexcept {
  auto constraints = subtract_width(input.constraints, 35.0f);
  constraints = subtract_width(constraints, 5.0f);
  const auto label = measure_checkbox_text(input.label);
  const CheckboxExtent size{
      label.width + 40.0f, label.height > 35.0f ? label.height : 35.0f};
  return {fixed(size), label, constraints,
          subtract_width(constraints, label.width)};
}

SettingsAutoSaveMetrics measure_settings_auto_save(
    CheckboxConstraints constraints, CheckboxTextMetrics label_text,
    CheckboxTextMetrics help_text) noexcept {
  constraints = subtract_width(constraints, 35.0f);
  constraints = subtract_width(constraints, 5.0f);
  const auto label = measure_checkbox_text(label_text);
  const auto help_constraints = subtract_height(constraints, fixed(label));
  const auto help = measure_checkbox_text(help_text);
  const CheckboxExtent text{
      label.width < help.width ? help.width : label.width,
      label.height + help.height};
  const CheckboxExtent size{
      text.width + 40.0f, text.height > 35.0f ? text.height : 35.0f};
  return {fixed(size), label, help, constraints, help_constraints,
          subtract_width(constraints, text.width)};
}

std::optional<SettingsContentMetrics> measure_settings_content_stack(
    const SettingsContentInput& input,
    const SettingsContentMeasurers& measurers) noexcept {
  if (input.tab == SettingsTab::credits) return std::nullopt;
  if (!measurers.checkbox_text ||
      (input.tab == SettingsTab::controls && !measurers.auto_save_help) ||
      (input.tab != SettingsTab::controls &&
       (!measurers.dropdown ||
        (input.tab == SettingsTab::game && !measurers.language_warning)))) {
    __builtin_trap();
  }
  ContentStack stack(input.constraints, measurers);
  if (input.tab == SettingsTab::game) {
    stack.dropdown(SettingsDropdown::language);
    stack.warning();
    stack.append_gap(20.0f);
    stack.dropdown(SettingsDropdown::realm);
    stack.append_gap(20.0f);
    for (const auto field : {SettingField::auto_join_squads,
                             SettingField::receive_squad_invites,
                             SettingField::hide_other_petals,
                             SettingField::equip_drops}) {
      stack.checkbox(field);
      stack.append_gap(10.0f);
    }
    return stack.finish();
  }
  if (input.tab == SettingsTab::graphics) {
    stack.dropdown(SettingsDropdown::quality);
    stack.append_gap(20.0f);
    for (const auto field : {SettingField::show_damage_numbers,
                             SettingField::screen_shake,
                             SettingField::live_icons}) {
      stack.checkbox(field);
      stack.append_gap(10.0f);
    }
    return stack.finish();
  }
  CheckboxSizeRange touch{}, keyboard{}, movement{};
  const auto visible = [&](SettingField field) noexcept {
    return settings_checkbox_visible(field, input.input_facts, input.input_mode);
  };
  const auto checkbox_with_gap = [&](SettingField field) noexcept {
    const auto row = stack.checkbox(field);
    stack.append_gap(10.0f);
    return with_trailing_gap(row);
  };
  if (visible(SettingField::touch_controls))
    touch = checkbox_with_gap(SettingField::touch_controls);
  if (visible(SettingField::keyboard_movement))
    keyboard = checkbox_with_gap(SettingField::keyboard_movement);
  if (settings_touch_layout(input.input_facts, input.input_mode)) {
    movement = checkbox_with_gap(SettingField::fixed_joystick);
  } else {
    const auto helper = checkbox_with_gap(SettingField::movement_helper);
    const auto search = checkbox_with_gap(SettingField::auto_search_petals);
    movement = {vertical(helper.minimum, search.minimum),
                vertical(helper.preferred, search.preferred),
                vertical(helper.maximum, search.maximum)};
  }
  const auto attack = stack.checkbox(SettingField::invert_attack);
  stack.append_gap(10.0f);
  const auto defend = stack.checkbox(SettingField::invert_defend);
  stack.append_gap(10.0f);
  const auto auto_save = stack.checkbox(SettingField::auto_save_loadout);
  stack.append_gap(10.0f);
  auto result = stack.finish();
  // The original optimized Controls stack sums the auto-save height first.
  result.size = {
      controls_extent(touch.minimum, keyboard.minimum, movement.minimum,
                      attack.minimum, defend.minimum, auto_save.minimum),
      controls_extent(touch.preferred, keyboard.preferred, movement.preferred,
                      attack.preferred, defend.preferred, auto_save.preferred),
      controls_extent(touch.maximum, keyboard.maximum, movement.maximum,
                      attack.maximum, defend.maximum, auto_save.maximum),
  };
  return result;
}

}  // namespace florr::client::ui

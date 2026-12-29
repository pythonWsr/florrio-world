#include "ui/settings_standard_content_renderer.hpp"

#include "render/canvas_commands.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

constexpr std::array fields{
    SettingField::auto_join_squads, SettingField::receive_squad_invites,
    SettingField::hide_other_petals, SettingField::equip_drops,
    SettingField::show_damage_numbers, SettingField::screen_shake,
    SettingField::live_icons, SettingField::touch_controls,
    SettingField::keyboard_movement, SettingField::movement_helper,
    SettingField::auto_search_petals, SettingField::fixed_joystick,
    SettingField::invert_attack, SettingField::invert_defend,
    SettingField::auto_save_loadout};

std::size_t dropdown_index(SettingsDropdown kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= 3) __builtin_trap();
  return index;
}

float nonnegative(float value) noexcept {
  return std::isnan(value) ? value : value > 0.0f ? value : 0.0f;
}

float constrained(float measured, float allocated) noexcept {
  return measured < allocated ? measured : allocated;
}

CheckboxExtent constrained(CheckboxExtent measured,
                           CheckboxExtent allocated) noexcept {
  return {constrained(measured.width, allocated.width),
          constrained(measured.height, allocated.height)};
}

bool visible(CheckboxClip clip, input::Point origin,
             CheckboxExtent extent) noexcept {
  return !(clip.left > origin.x + extent.width ||
           clip.left + clip.width < origin.x ||
           clip.top > origin.y + extent.height ||
           clip.top + clip.height < origin.y);
}

input::Affine translated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + a * x + y * c, top + b * x + y * d};
}

input::Affine untranslated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + a * -x - y * c, top + b * -x - d * y};
}

float centered(float parent, float child) noexcept {
  return parent * 0.5f - child * 0.5f;
}

CheckboxConstraints after_width(CheckboxConstraints constraints,
                                float width) noexcept {
  constraints.minimum.width = nonnegative(constraints.minimum.width - width);
  constraints.maximum.width = nonnegative(constraints.maximum.width - width);
  return constraints;
}

}  // namespace

SettingsDropdownOwner& SettingsStandardDropdowns::owner(
    SettingsDropdown kind) const noexcept {
  auto* result = kind == SettingsDropdown::language
                     ? language
                     : kind == SettingsDropdown::realm ? realm : quality;
  if (!result || result->kind() != kind) __builtin_trap();
  return *result;
}

SettingsStandardContent::SettingsStandardContent(
    render::TextMeasurer& measurer, render::TextMeasurementHost host) noexcept
    : measurer_(measurer), host_(host) {
  for (std::size_t index = 0; index < fields.size(); ++index)
    checkboxes_[index].control.pointer.id = {
        0x53530000u + static_cast<std::uint32_t>(fields[index])};
}

std::size_t SettingsStandardContent::checkbox_index(
    SettingField field) noexcept {
  for (std::size_t index = 0; index < fields.size(); ++index)
    if (fields[index] == field) return index;
  __builtin_trap();
}

void SettingsStandardContent::set_label(SettingField field,
                                        std::string_view text) {
  checkboxes_[checkbox_index(field)].label.set_text(text);
}

void SettingsStandardContent::set_language_warning(std::string_view text) {
  language_warning_.set_text(text);
}

void SettingsStandardContent::set_auto_save_help(std::string_view text) {
  auto_save_help_.set_text(text);
}

void SettingsStandardContent::bind(SettingField field,
                                   CheckboxBinding binding) noexcept {
  control(field).binding = binding;
}

CheckboxControl& SettingsStandardContent::control(SettingField field) noexcept {
  return checkboxes_[checkbox_index(field)].control;
}

const CheckboxControl& SettingsStandardContent::control(
    SettingField field) const noexcept {
  return checkboxes_[checkbox_index(field)].control;
}

void SettingsStandardContent::invalidate_measurements() noexcept {
  for (auto& checkbox : checkboxes_) checkbox.label.invalidate();
  language_warning_.invalidate_measurements();
  auto_save_help_.invalidate();
}

CheckboxTextMetrics SettingsStandardContent::text_metrics(
    render::MeasuredText& text) noexcept {
  return {measurer_.width(text), text.font_size(), 0.12f};
}

std::optional<SettingsStandardContentMetrics> SettingsStandardContent::measure(
    const SettingsContentInput& input,
    const SettingsStandardDropdowns& dropdowns) {
  if (input.tab == SettingsTab::credits) return {};
  SettingsStandardContentMetrics result{.tab = input.tab};
  struct Measurement {
    SettingsStandardContent& owner;
    const SettingsStandardDropdowns& dropdowns;
    SettingsStandardContentMetrics& result;
  } context{*this, dropdowns, result};
  auto stack = measure_settings_content_stack(
      input,
      {.context = &context,
       .checkbox_text =
           [](void* opaque, SettingField field) noexcept {
             auto& context = *static_cast<Measurement*>(opaque);
             auto& text = context.owner.checkboxes_[checkbox_index(field)].label;
             return context.owner.text_metrics(text);
           },
       .auto_save_help =
           [](void* opaque) noexcept {
             auto& owner = static_cast<Measurement*>(opaque)->owner;
             return owner.text_metrics(owner.auto_save_help_);
           },
       .dropdown =
           [](void* opaque, SettingsDropdown kind,
              CheckboxConstraints constraints) noexcept {
             auto& context = *static_cast<Measurement*>(opaque);
             auto metrics = context.dropdowns.owner(kind).measure(constraints);
             context.result.dropdowns[dropdown_index(kind)] = metrics;
             return metrics.size;
           },
       .language_warning =
           [](void* opaque, float width) noexcept {
             auto& owner = static_cast<Measurement*>(opaque)->owner;
             owner.language_warning_.layout(width, owner.host_);
             const auto extent = owner.language_warning_.measure(owner.measurer_);
             return CheckboxExtent{extent.width, extent.height};
           }});
  if (!stack) return {};
  result.stack = *stack;
  return result;
}

SettingsStandardContentResult SettingsStandardContent::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const SettingsStandardContentMetrics& metrics,
    const SettingsStandardContentView& view,
    const SettingsStandardDropdowns& dropdowns) {
  SettingsStandardContentResult result;
  auto transform = view.transform;
  auto state = view.canvas_state;
  float top = 0.0f;
  for (const auto& cell : metrics.stack.content()) {
    const input::Point origin{view.clip_origin.x + 0.0f,
                              view.clip_origin.y + top};
    const auto allocated =
        constrained(cell.size.minimum, cell.constraints.minimum);
    if (!visible(view.clip, origin, allocated)) {
      top = cell.size.minimum.height + top;
      continue;
    }
    transform = translated(transform, 0.0f, top);
    if (cell.kind == SettingsContentCellKind::dropdown) {
      if (!cell.dropdown) __builtin_trap();
      const auto kind = *cell.dropdown;
      const auto index = dropdown_index(kind);
      if (!metrics.dropdowns[index]) __builtin_trap();
      SettingsDropdownPaintContext context{
          .canvas = view.context,
          .transform = transform,
          .text_state = state,
      };
      const auto anchor = dropdowns.owner(kind).render_row(
          commands, context,
          {.metrics = *metrics.dropdowns[index],
           .vertical_alignment = CheckboxAlignment::center,
           .clip = view.clip,
           .clip_origin = origin,
           .focus = view.dropdown_focus[index],
           .style = {.palette = view.palette}});
      if (anchor) result.dropdowns[result.dropdown_count++] = {kind, *anchor};
    } else if (cell.kind == SettingsContentCellKind::language_warning) {
      render_wrapped_text(
          commands, measurer_, language_warning_,
          cell.constraints.minimum.width, host_,
          {.context = view.context,
           .transform = transform,
           .clip = view.clip,
           .clip_origin = origin,
           .allocated = {allocated.width, allocated.height},
           .palette = view.palette,
           .canvas_state = state});
    } else if (cell.kind == SettingsContentCellKind::checkbox) {
      if (!cell.field) __builtin_trap();
      const auto field = *cell.field;
      auto& owner = checkboxes_[checkbox_index(field)];
      const float row_height = cell.size.minimum.height;
      auto row_transform = transform;
      const auto row_visible = [&](float left, float child_top,
                                   CheckboxExtent size,
                                   CheckboxConstraints constraints) noexcept {
        return visible(view.clip,
                       {origin.x + left, origin.y + child_top},
                       constrained(size, constraints.minimum));
      };
      const float indicator_top = centered(row_height, 35.0f);
      if (row_visible(0.0f, indicator_top, {35.0f, 35.0f},
                      cell.constraints)) {
        row_transform = translated(row_transform, 0.0f, indicator_top);
        const auto indicator_transform =
            translated(row_transform, 17.5f, 17.5f);
        update_checkbox_animation(owner.control.animation,
                                  owner.control.binding.checked(), view.clock);
        render_checkbox_square(
            commands, state,
            {.context = view.context,
             .progress = owner.control.animation.progress,
             .palette = view.palette,
             .pending_transform = indicator_transform});
        const auto region = input::rectangle(indicator_transform, -12.5f,
                                              -12.5f, 25.0f, 25.0f);
        result.checkboxes[result.checkbox_count++] = {field, region};
        if (view.interactive) {
          owner.control.pointer.clip = view.input_clip;
          register_checkbox(registry, owner.control, region);
        }
        row_transform = untranslated(row_transform, 0.0f, indicator_top);
      }
      auto remaining = after_width(cell.constraints, 35.0f);
      const float gap_top = centered(row_height, 0.0f);
      if (row_visible(35.0f, gap_top, {5.0f, 0.0f}, remaining)) {
        row_transform = translated(row_transform, 35.0f, gap_top);
        row_transform = untranslated(row_transform, 35.0f, gap_top);
      }
      remaining = after_width(remaining, 5.0f);
      const CheckboxExtent text{
          cell.help && cell.label.width < cell.help->width
              ? cell.help->width
              : cell.label.width,
          cell.label.height + (cell.help ? cell.help->height : 0.0f)};
      const float text_top = centered(row_height, text.height);
      if (row_visible(40.0f, text_top, text, remaining)) {
        row_transform = translated(row_transform, 40.0f, text_top);
        const auto paint_text = [&](render::MeasuredText& text_owner,
                                    float text_y, CheckboxExtent size,
                                    CheckboxConstraints constraints) noexcept {
          if (!visible(view.clip,
                       {origin.x + 40.0f,
                        origin.y + text_top + text_y},
                       constrained(size, constraints.minimum)))
            return;
          row_transform = translated(row_transform, 0.0f, text_y);
          const auto text_transform = translated(row_transform, 0.0f, 0.0f);
          render_measured_checkbox_text(
              commands, state, measurer_, text_owner,
              {.context = view.context,
               .outline_ratio = 0.12f,
               .palette = view.palette,
               .pending_transform = text_transform});
          row_transform = untranslated(row_transform, 0.0f, text_y);
        };
        if (cell.help) {
          paint_text(owner.label, 0.0f, cell.label, remaining);
          remaining.minimum.height =
              nonnegative(remaining.minimum.height - cell.label.height);
          remaining.maximum.height =
              nonnegative(remaining.maximum.height - cell.label.height);
          paint_text(auto_save_help_, cell.label.height, *cell.help, remaining);
        } else {
          const auto text_transform = translated(row_transform, 0.0f, 0.0f);
          render_measured_checkbox_text(
              commands, state, measurer_, owner.label,
              {.context = view.context,
               .outline_ratio = 0.12f,
               .palette = view.palette,
               .pending_transform = text_transform});
        }
      }
    }
    transform = untranslated(transform, 0.0f, top);
    top = cell.size.minimum.height + top;
  }
  return result;
}

bool SettingsStandardContent::activate(
    SettingField field, const CheckboxActivation& activation,
    input::InputGeneration generation) noexcept {
  return activate_checkbox(control(field).binding, activation, generation);
}

void SettingsStandardContent::release(input::InputRegistry& registry) noexcept {
  for (auto& checkbox : checkboxes_)
    registry.forget_target(checkbox.control.pointer);
}

}  // namespace florr::client::ui

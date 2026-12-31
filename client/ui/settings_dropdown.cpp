#include "ui/settings_dropdown.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

CheckboxSizeRange fixed(CheckboxExtent size) noexcept {
  return {size, size, size};
}

void subtract_width(CheckboxConstraints& constraints, float width) noexcept {
  constraints.minimum.width = nonnegative(constraints.minimum.width - width);
  constraints.maximum.width = nonnegative(constraints.maximum.width - width);
}

input::Affine composed(const input::Affine& parent,
                       const input::Affine& local) noexcept {
  return {
      parent[4] * 0.0f + (parent[0] * local[0] + parent[2] * local[1]),
      parent[5] * 0.0f + (parent[1] * local[0] + parent[3] * local[1]),
      parent[4] * 0.0f + (parent[0] * local[2] + parent[2] * local[3]),
      parent[5] * 0.0f + (parent[1] * local[2] + parent[3] * local[3]),
      parent[4] + (parent[0] * local[4] + parent[2] * local[5]),
      parent[5] + (parent[1] * local[4] + parent[3] * local[5]),
  };
}

void translate(SettingsDropdownPaintContext& context, float x,
               float y) noexcept {
  context.transform =
      composed(context.transform, {1.0f, 0.0f, 0.0f, 1.0f, x, y});
  context.transform_pending = true;
}

void scale(SettingsDropdownPaintContext& context, float x, float y) noexcept {
  context.transform =
      composed(context.transform, {x, 0.0f, 0.0f, y, 0.0f, 0.0f});
  context.transform_pending = true;
}

void synchronize(render::CanvasCommands& commands,
                 SettingsDropdownPaintContext& context) noexcept {
  if (!context.transform_pending) return;
  context.transform_pending = false;
  if (std::bit_cast<std::array<std::uint32_t, 6>>(context.transform) ==
      std::bit_cast<std::array<std::uint32_t, 6>>(context.synchronized_transform))
    return;
  context.synchronized_transform = context.transform;
  commands.set_transform(context.canvas, context.transform);
}

std::optional<input::Affine> pending_transform(
    const SettingsDropdownPaintContext& context) noexcept {
  if (!context.transform_pending ||
      std::bit_cast<std::array<std::uint32_t, 6>>(context.transform) ==
          std::bit_cast<std::array<std::uint32_t, 6>>(
              context.synchronized_transform))
    return {};
  return context.transform;
}

float vertical_offset(CheckboxAlignment alignment, float row,
                      float cell) noexcept {
  switch (alignment) {
    case CheckboxAlignment::center:
      return row * 0.5f - cell * 0.5f;
    case CheckboxAlignment::end:
      return row - cell;
    default:
      return 0.0f;
  }
}

float constrained(float size, float minimum) noexcept {
  return size < minimum ? size : minimum;
}

bool visible(const SettingsDropdownRowView& view,
             const SettingsDropdownCell& cell, float x, float y) noexcept {
  if (!view.clip) return true;
  const auto& clip = *view.clip;
  const float left = view.clip_origin.x + x;
  const float top = y + view.clip_origin.y;
  return !(clip.left > constrained(cell.size.minimum.width,
                                  cell.constraints.minimum.width) + left ||
           clip.left + clip.width < left ||
           clip.top > top + constrained(cell.size.minimum.height,
                                        cell.constraints.minimum.height) ||
           clip.top + clip.height < top);
}

void untranslate(SettingsDropdownPaintContext& context, float x,
                 float y) noexcept {
  const auto previous = context.transform;
  translate(context, 0.0f, 0.0f);
  context.transform[4] =
      previous[4] + (previous[0] * -x - previous[2] * y);
  context.transform[5] =
      previous[5] + (previous[1] * -x - previous[3] * y);
}

std::optional<input::Point> activated_point(
    const SettingsDropdownPopupInput& input) noexcept {
  if (input.activated.empty()) return {};
  const auto first = input.activated.front();
  if (first.kind == SettingsScrollPointerId::Kind::mouse)
    return input.mouse_held ? std::optional{input.mouse} : std::nullopt;
  for (const auto& pointer : input.pointers)
    if (pointer.id == first) return pointer.position;
  return {};
}

CheckboxColor popup_highlight(CheckboxColor color) noexcept {
  for (auto& channel : color)
    channel = static_cast<std::uint8_t>(
        static_cast<float>(255u - channel) * 0.2f +
        static_cast<float>(channel) * 0.8f);
  return color;
}

}  // namespace

SettingsDropdownFocus SettingsDropdownPopupRuntime::focus(
    const input::InputRegistry& registry,
    const input::PointerTarget& control) const noexcept {
  const auto* focused = registry.focused_target();
  if (focused == &control) return SettingsDropdownFocus::control;
  if (focused == &target) return SettingsDropdownFocus::scroll_area;
  if (focused == &horizontal_target)
    return SettingsDropdownFocus::horizontal_scroll_control;
  if (focused == &vertical_target)
    return SettingsDropdownFocus::vertical_scroll_control;
  return SettingsDropdownFocus::none;
}

void SettingsDropdownPopupRuntime::release_focus(
    input::InputRegistry& registry,
    const input::PointerTarget& control) noexcept {
  if (SettingsDropdownOwner::owns_focus(focus(registry, control)))
    registry.focus_target(nullptr);
}

void SettingsDropdownPopupRuntime::release(
    input::InputRegistry& registry) noexcept {
  registry.forget_target(target);
  registry.forget_target(horizontal_target);
  registry.forget_target(vertical_target);
}

SettingsDropdownFocus SettingsDropdownOwner::advance_control(
    input::InputRegistry& registry, input::PointerTarget& control,
    SettingsDropdownPopupRuntime& runtime) noexcept {
  const auto count = static_cast<std::uint32_t>(options_.size());
  if (state_.hover_initialized && count <= state_.hover)
    state_.hover = count - 1u;
  auto focus = runtime.focus(registry, control);
  if (!owns_focus(focus)) {
    runtime.expanded = false;
    state_.hover_initialized = false;
    return focus;
  }
  if (control.pointer.keyboard_pressed) {
    if (state_.hover_initialized) state_.selected = state_.hover;
    registry.advance_focus();
  }
  if (runtime.expanded) {
    bool activated = false;
    if (control.pointer.generation == registry.generation()) {
      activated = control.pointer.primary_pressed;
      for (const auto& contact : registry.touch_contacts())
        if (contact.click_target == &control && contact.point.newly_started)
          activated = true;
    }
    if (activated || control.pointer.keyboard_pressed)
      runtime.release_focus(registry, control);
  } else {
    runtime.expanded = true;
  }
  focus = runtime.focus(registry, control);
  if (!owns_focus(focus)) state_.hover_initialized = false;
  return focus;
}

SettingsDropdownOwner::SettingsDropdownOwner(
    render::TextMeasurer& measurer, SettingsDropdown kind,
    SettingsDropdownLabels labels, std::uint32_t selected_index)
    : measurer_(measurer), kind_(kind), state_{selected_index, 0, false} {
  const auto append = [this](std::string_view label,
                             SettingsDropdownValue value) {
    options_.push_back(
        {render::MeasuredText{label, 16.0f}, std::move(value), 0.12f});
  };
  switch (kind_) {
    case SettingsDropdown::realm:
      options_.reserve(4);
      append({}, SettingsRealmChoice{""});
      append(labels.realm[0].empty() ? "Juliett (US)" : labels.realm[0],
             SettingsRealmChoice{"vultr-miami"});
      append(labels.realm[1].empty() ? "Romeo (EU)" : labels.realm[1],
             SettingsRealmChoice{"vultr-frankfurt"});
      append(labels.realm[2].empty() ? "Sierra (ASIA)" : labels.realm[2],
             SettingsRealmChoice{"vultr-tokyo"});
      break;
    case SettingsDropdown::quality:
      options_.reserve(3);
      append({}, SettingsQuality::low);
      append({}, SettingsQuality::medium);
      append({}, SettingsQuality::high);
      break;
    case SettingsDropdown::language:
      options_.reserve(8);
      append({}, SettingsLanguageChoice{""});
      append("English (US)", SettingsLanguageChoice{"en_US"});
      append("\xe4\xb8\xad\xe6\x96\x87\xef\xbc\x88\xe7\xae\x80\xe4\xbd\x93"
             "\xef\xbc\x89", SettingsLanguageChoice{"zh_CN"});
      append("\xe4\xb8\xad\xe6\x96\x87 (\xe7\xb9\x81\xe9\xab\x94)",
             SettingsLanguageChoice{"zh_TW"});
      append("Ti\xe1\xba\xbfng Vi\xe1\xbb\x87t",
             SettingsLanguageChoice{"vi_VN"});
      append("Portugu\xc3\xaas (Brasil)", SettingsLanguageChoice{"pt_BR"});
      append("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e",
             SettingsLanguageChoice{"ja_JP"});
      append("\xd0\xa0\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9",
             SettingsLanguageChoice{"ru_RU"});
      break;
  }
  set_labels(labels);
}

void SettingsDropdownOwner::set_labels(SettingsDropdownLabels labels) {
  label_.set_text(labels.title);
  if (kind_ == SettingsDropdown::quality) {
    for (std::size_t index = 0; index < options_.size(); ++index)
      options_[index].label.set_text(labels.quality[index]);
  } else if (kind_ == SettingsDropdown::realm) {
    options_.front().label.set_text(labels.automatic);
    for (std::size_t index = 0; index < labels.realm.size(); ++index)
      if (!labels.realm[index].empty())
        options_[index + 1].label.set_text(labels.realm[index]);
  } else {
    options_.front().label.set_text(labels.automatic);
  }
}

float SettingsDropdownOwner::measure_option(
    SettingsDropdownOption& option) noexcept {
  return measure_checkbox_text(
      {measurer_.width(option.label), option.label.font_size(),
       option.outline_ratio}).width;
}

void SettingsDropdownOwner::resize_option_text(
    SettingsDropdownOption& option) noexcept {
  const auto font_size =
      static_cast<float>(static_cast<double>(sizing_.height) * 0.65);
  if (option.label.font_size() != font_size)
    option.label.set_font_size(font_size);
}

float SettingsDropdownOwner::measure_control_width(
    float remaining_minimum_width) noexcept {
  if (sizing_.fill_width) return remaining_minimum_width;

  float width = sizing_.height + 5.0f + 5.0f;
  if (sizing_.fit_options) {
    for (auto& option : options_) {
      resize_option_text(option);
      const float candidate =
          sizing_.height + measure_option(option) + 5.0f + 5.0f;
      width = width < candidate ? candidate : width;
    }
  } else if (state_.selected < options_.size()) {
    auto& option = options_[state_.selected];
    resize_option_text(option);
    width = width + measure_option(option);
  }
  return width;
}

SettingsDropdownMetrics SettingsDropdownOwner::measure(
    CheckboxConstraints constraints) noexcept {
  SettingsDropdownMetrics result;
  result.remaining_constraints = constraints;
  auto& remaining = result.remaining_constraints;
  CheckboxExtent accumulated{};

  const auto label = measure_checkbox_text(
      {measurer_.width(label_), label_.font_size(), 0.12f});
  result.cells[0] = {remaining, fixed(label)};
  accumulated.width = label.width + accumulated.width;
  accumulated.height =
      accumulated.height < label.height ? label.height : accumulated.height;
  subtract_width(remaining, label.width);

  result.cells[1] = {remaining, fixed({5.0f, 0.0f})};
  accumulated.height = nonnegative(accumulated.height);
  accumulated.width = accumulated.width + 5.0f;
  remaining.minimum.width = nonnegative(remaining.minimum.width + -5.0f);
  remaining.maximum.width = nonnegative(remaining.maximum.width + -5.0f);

  const float width = measure_control_width(remaining.minimum.width);
  const CheckboxExtent control{width, sizing_.height};
  result.cells[2] = {remaining, fixed(control)};
  accumulated.width = width + accumulated.width;
  accumulated.height =
      control.height > accumulated.height ? control.height : accumulated.height;
  subtract_width(remaining, width);
  result.size = fixed(accumulated);
  return result;
}

void SettingsDropdownOwner::render_closed(
    render::CanvasCommands& commands, SettingsDropdownPaintContext& context,
    CheckboxExtent extent, SettingsDropdownFocus focus,
    const SettingsDropdownStyle& style) noexcept {
  const auto outer = context;
  const auto canvas = context.canvas;
  commands.save(canvas);
  commands.set_line_width(canvas, style.line_width);
  if (!context.text_state.round_join_cached) {
    commands.set_line_join(canvas, render::LineJoin::round);
    context.text_state.round_join_cached = true;
  }
  translate(context, 0.0f, 0.0f);
  if (style.background_visible) {
    commands.begin_path(canvas);
    const auto fill = style.palette.apply(style.fill);
    commands.set_fill_color(canvas, fill[0], fill[1], fill[2]);
    synchronize(commands, context);
    commands.fill_rect(canvas, {0.0f, 0.0f, extent.width, extent.height});
    const auto stroke = style.palette.apply(style.stroke);
    commands.set_stroke_color(canvas, stroke[0], stroke[1], stroke[2]);
    commands.stroke_rect(canvas, {0.0f, 0.0f, extent.width, extent.height});
  }

  const float arrow_left = extent.width - extent.height;
  if (state_.selected < options_.size()) {
    const auto selected_context = context;
    commands.save(canvas);
    commands.begin_path(canvas);
    synchronize(commands, context);
    commands.rect(canvas,
                  {5.0f, 0.0f, arrow_left + -5.0f + -5.0f, extent.height});
    commands.clip(canvas);
    auto& option = options_[state_.selected];
    const auto font_size =
        static_cast<float>(static_cast<double>(extent.height) * 0.65);
    if (option.label.font_size() != font_size)
      option.label.set_font_size(font_size);
    const float top = static_cast<float>(
        static_cast<double>(extent.height * 0.5f) +
        static_cast<double>(static_cast<float>(
            static_cast<double>(font_size) * -1.4)) * 0.5);
    translate(context, 5.0f, top);
    render_measured_checkbox_text(
        commands, context.text_state, measurer_, option.label,
        {.context = canvas,
         .outline_ratio = option.outline_ratio,
         .palette = style.palette,
         .pending_transform = pending_transform(context)});
    context = selected_context;
    commands.begin_path(canvas);
    commands.restore(canvas);
  }

  translate(context, arrow_left, 0.0f);
  scale(context, extent.height, extent.height);
  commands.set_line_width(canvas, style.line_width / extent.height);
  if (owns_focus(focus)) {
    translate(context, 0.5f, 0.5f);
    scale(context, 1.0f, -1.0f);
    translate(context, -0.5f, -0.5f);
  }
  const auto arrow = style.palette.apply(style.arrow);
  commands.set_stroke_color(canvas, arrow[0], arrow[1], arrow[2]);
  commands.set_fill_color(canvas, arrow[0], arrow[1], arrow[2]);
  commands.begin_path(canvas);
  synchronize(commands, context);
  commands.move_to(canvas, 0.3f, 0.4f);
  commands.line_to(canvas, 0.7f, 0.4f);
  commands.line_to(canvas, 0.5f, 0.6f);
  commands.close_path(canvas);
  commands.fill(canvas);
  commands.stroke(canvas);
  context = outer;
  commands.begin_path(canvas);
  commands.restore(canvas);
}

std::optional<SettingsDropdownPopupAnchor> SettingsDropdownOwner::render_row(
    render::CanvasCommands& commands, SettingsDropdownPaintContext& context,
    const SettingsDropdownRowView& view) noexcept {
  const auto outer = context;
  const float row_height = view.metrics.size.minimum.height;
  const auto& label = view.metrics.cells[0];
  const float label_top = vertical_offset(
      view.vertical_alignment, row_height, label.size.minimum.height);
  if (visible(view, label, 0.0f, label_top)) {
    translate(context, 0.0f, label_top);
    const auto label_context = context;
    translate(context, 0.0f, 0.0f);
    render_measured_checkbox_text(
        commands, context.text_state, measurer_, label_,
        {.context = context.canvas,
         .outline_ratio = 0.12f,
         .palette = view.style.palette,
         .pending_transform = pending_transform(context)});
    context = label_context;
    context.transform_pending = true;
    untranslate(context, 0.0f, label_top);
  }

  const auto& gap = view.metrics.cells[1];
  float left = label.size.minimum.width + 0.0f;
  const float gap_top = vertical_offset(
      view.vertical_alignment, row_height, gap.size.minimum.height);
  if (visible(view, gap, left, gap_top)) {
    translate(context, left, gap_top);
    untranslate(context, left, gap_top);
  }

  const auto& control = view.metrics.cells[2];
  left = gap.size.minimum.width + left;
  const float control_top = vertical_offset(
      view.vertical_alignment, row_height, control.size.minimum.height);
  std::optional<SettingsDropdownPopupAnchor> anchor;
  if (visible(view, control, left, control_top)) {
    translate(context, left, control_top);
    const float allocated = control.constraints.minimum.width;
    const float content = measure_control_width(allocated);
    if (content > allocated) {
      const auto clipped = context;
      commands.save(context.canvas);
      commands.begin_path(context.canvas);
      synchronize(commands, context);
      commands.rect(
          context.canvas,
          {0.0f, 0.0f, allocated,
           constrained(sizing_.height, control.constraints.minimum.height)});
      commands.clip(context.canvas);
      render_closed(commands, context, {allocated, sizing_.height}, view.focus,
                    view.style);
      context = clipped;
      commands.begin_path(context.canvas);
      commands.restore(context.canvas);
    } else {
      render_closed(commands, context, {content, sizing_.height}, view.focus,
                    view.style);
    }
    if (owns_focus(view.focus)) {
      const auto& matrix = context.transform;
      const input::Point origin{
          matrix[4] + (matrix[0] * 0.0f + matrix[2] * 0.0f),
          matrix[5] + (matrix[1] * 0.0f + matrix[3] * 0.0f)};
      anchor = SettingsDropdownPopupAnchor{
          origin,
          {matrix[4] + (matrix[0] + matrix[2]) - origin.x,
           matrix[5] + (matrix[1] + matrix[3]) - origin.y},
          allocated};
    }
    untranslate(context, left, control_top);
  }
  context = outer;
  context.transform_pending = true;
  return anchor;
}

SettingsDropdownPopupResult SettingsDropdownOwner::render_popup(
    render::CanvasCommands& commands, SettingsDropdownPaintContext& context,
    SettingsDropdownPopupRuntime& runtime,
    const SettingsDropdownPopupView& view) noexcept {
  const auto outer = context;
  context.transform = {1, 0, 0, 1, 0, 0};
  context.transform_pending = true;
  translate(context, view.anchor.origin.x, view.anchor.origin.y);
  scale(context, view.anchor.scale.x, view.anchor.scale.y);
  float width = measure_control_width(view.anchor.allocated_width);
  SettingsDropdownPopupResult result{view.focus};
  if (!advance_popup_keyboard(view.focus, view.up, view.down)) {
    context = outer;
    context.transform_pending = true;
    return result;
  }

  const auto canvas = context.canvas;
  commands.save(canvas);
  const float font_size =
      static_cast<float>(static_cast<double>(sizing_.height) * 0.65);
  const float row_text_height =
      static_cast<float>(static_cast<double>(font_size) * 1.2);
  for (auto& option : options_) {
    resize_option_text(option);
    const float candidate = measure_option(option) + 10.0f;
    width = candidate > width ? candidate : width;
  }
  commands.set_line_width(canvas, 1.0f);
  const auto count = static_cast<std::uint32_t>(options_.size());
  const float rows = static_cast<float>(count);
  const float content_height = static_cast<float>(count - 1) * 3.0f +
                               (rows * row_text_height + 10.0f);
  const float visible_rows = rows < 4.5f ? rows : 4.5f;
  const float viewport_height = (visible_rows + -1.0f) * 3.0f +
                                (visible_rows * row_text_height + 10.0f);
  if (!context.text_state.round_cap_cached) {
    commands.set_line_cap(canvas, render::LineCap::round);
    context.text_state.round_cap_cached = true;
  }
  auto complement = view.style.fill;
  for (auto& channel : complement) channel ^= 255;
  const auto border = view.style.palette.apply(complement);
  commands.set_stroke_color(canvas, border[0], border[1], border[2]);
  synchronize(commands, context);
  commands.stroke_rect(canvas, {0.0f, sizing_.height, width, viewport_height});
  const auto fill = view.style.palette.apply(view.style.fill);
  commands.set_fill_color(canvas, fill[0], fill[1], fill[2]);
  synchronize(commands, context);
  commands.fill_rect(canvas, {0.0f, sizing_.height, width, viewport_height});
  commands.begin_path(canvas);
  synchronize(commands, context);
  commands.rect(canvas, {0.0f, sizing_.height, width, viewport_height});
  commands.clip(canvas);

  const auto viewport_polygon = input::rectangle(
      context.transform, 0.0f, sizing_.height, width, viewport_height);
  float left = viewport_polygon[0].x, right = left;
  float top = viewport_polygon[0].y, bottom = top;
  for (const auto point : viewport_polygon) {
    left = std::min(left, point.x);
    right = std::max(right, point.x);
    top = std::min(top, point.y);
    bottom = std::max(bottom, point.y);
  }
  SettingsDropdownPopupGeometry geometry{
      {left, top}, {right - left, bottom - top},
      {width, content_height}, row_text_height};
  result.geometry = geometry;
  auto scroll_frame = view.scroll;
  scroll_frame.viewport = geometry.viewport;
  scroll_frame.content = geometry.content;
  auto popup_input = view.input;
  if (view.registry) {
    auto& registry = *view.registry;
    auto& target = runtime.target;
    target.gesture_target = true;
    target.accepts_wheel = true;
    target.accepts_focus = true;
    target.clip = view.input_clip;
    registry.register_target(target, viewport_polygon);
    runtime.pointers.clear();
    runtime.activated.clear();
    const auto mouse_id =
        SettingsScrollPointerId{SettingsScrollPointerId::Kind::mouse, -1};
    if (popup_input.mouse_held)
      runtime.pointers.push_back({mouse_id, popup_input.mouse});
    const auto& direct = target.pointer;
    const bool current = direct.generation == registry.generation();
    if (current && direct.primary_pressed)
      runtime.activated.push_back(mouse_id);
    std::optional<SettingsScrollPointer> sole;
    std::size_t owned = 0;
    for (const auto& contact : registry.touch_contacts()) {
      const auto id = SettingsScrollPointerId{
          SettingsScrollPointerId::Kind::touch, contact.point.identifier.value};
      const SettingsScrollPointer point{id, contact.point.position};
      runtime.pointers.push_back(point);
      if (contact.click_target == &target && contact.point.newly_started)
        runtime.activated.push_back(id);
      if (contact.gesture_target == &target) {
        sole = point;
        ++owned;
      }
    }
    if (owned != 1) sole.reset();
    scroll_frame.pointer_movement = advance_settings_scroll_capture(
        runtime.capture, runtime.motion, {sole, runtime.pointers});
    scroll_frame.current_input = current;
    scroll_frame.direct_pointer_interaction =
        settings_scroll_direct_interaction(direct, registry.generation());
    scroll_frame.wheel_target = registry.wheel_target() == &target;
    popup_input.pointers = runtime.pointers;
    popup_input.activated = runtime.activated;
  }
  advance_settings_scroll(runtime.motion, scroll_frame);

  context.transform = {1, 0, 0, 1, 0, 0};
  context.transform_pending = true;
  translate(context, geometry.origin.x - runtime.motion.displayed.x,
            geometry.origin.y - runtime.motion.displayed.y);
  scale(context, runtime.motion.scale, runtime.motion.scale);
  const auto active = activated_point(popup_input);
  const auto inside = [&](const input::Rectangle& row,
                          input::Point point) noexcept {
    return (!popup_input.inside_carried_clip ||
            popup_input.inside_carried_clip(popup_input.clip_context, point)) &&
           input::contains(viewport_polygon, point) &&
           input::contains(row, point);
  };
  float row_top = 5.0f;
  const float row_height = row_text_height + 3.0f;
  for (std::uint32_t index = 0; index < count; ++index) {
    const float hit_top = row_top + -1.5f;
    const auto row = input::rectangle(
        context.transform, 0.0f, hit_top, width, row_height);
    const bool mouse_hit = inside(row, view.input.mouse);
    const bool active_hit = active && inside(row, *active);
    if (active_hit) {
      result.focus = release_focus(result.focus);
      state_.selected = index;
    }
    if ((active ? active_hit : mouse_hit) ||
        (state_.hover_initialized && state_.hover == index)) {
      const auto highlight =
          view.style.palette.apply(popup_highlight(view.style.fill));
      commands.set_fill_color(canvas, highlight[0], highlight[1], highlight[2]);
      synchronize(commands, context);
      commands.fill_rect(canvas, {0.0f, hit_top, width, row_height});
      state_.hover_initialized = true;
      state_.hover = index;
    }
    auto& option = options_[index];
    const auto before_text = context;
    const float text_top = static_cast<float>(
        static_cast<double>(row_text_height * 0.5f + row_top) +
        static_cast<double>(static_cast<float>(
            static_cast<double>(option.label.font_size()) * -1.4)) * 0.5);
    translate(context, 5.0f, text_top);
    render_measured_checkbox_text(
        commands, context.text_state, measurer_, option.label,
        {.context = canvas,
         .outline_ratio = option.outline_ratio,
         .palette = view.style.palette,
         .pending_transform = pending_transform(context)});
    context = before_text;
    context.transform_pending = true;
    row_top = row_height + row_top;
  }
  context.transform = {1, 0, 0, 1, 0, 0};
  context.transform_pending = true;
  auto bar_frame = view.scrollbars;
  bar_frame.desktop_pointer_available = !scroll_frame.touch_physics;
  if (view.registry) {
    bar_frame.pointers = runtime.pointers;
    const auto first_activation = [&](const input::PointerTarget& target)
        -> std::optional<SettingsScrollPointerId> {
      if (target.pointer.generation != view.registry->generation()) return {};
      if (target.pointer.primary_pressed)
        return SettingsScrollPointerId{SettingsScrollPointerId::Kind::mouse, -1};
      for (const auto& contact : view.registry->touch_contacts())
        if (contact.click_target == &target && contact.point.newly_started)
          return SettingsScrollPointerId{
              SettingsScrollPointerId::Kind::touch,
              contact.point.identifier.value};
      return {};
    };
    bar_frame.activated_horizontal = first_activation(runtime.horizontal_target);
    bar_frame.activated_vertical = first_activation(runtime.vertical_target);
  }
  bar_frame.origin = geometry.origin;
  bar_frame.viewport = geometry.viewport;
  bar_frame.content = geometry.content;
  bar_frame.padding = 8.0f;
  const auto bars =
      advance_settings_scrollbars(runtime.scrollbars, runtime.motion, bar_frame);
  if (view.registry) {
    const auto register_thumb = [&](input::PointerTarget& target,
                                    const SettingsScrollbarThumb& thumb) {
      if (!thumb.visible || !thumb.interactive) return;
      auto clip = input::ScreenClip{left, top, right, bottom};
      if (view.input_clip) {
        clip.left = std::max(clip.left, view.input_clip->left);
        clip.top = std::max(clip.top, view.input_clip->top);
        clip.right = std::min(clip.right, view.input_clip->right);
        clip.bottom = std::min(clip.bottom, view.input_clip->bottom);
      }
      target.clip = clip;
      target.accepts_focus = true;
      target.retain_capture = thumb.retain_capture;
      view.registry->register_target(
          target, input::rectangle({1, 0, 0, 1, 0, 0}, thumb.bounds.left,
                                   thumb.bounds.top, thumb.bounds.width,
                                   thumb.bounds.height));
    };
    register_thumb(runtime.horizontal_target, bars.horizontal);
    register_thumb(runtime.vertical_target, bars.vertical);
  }
  render_settings_scrollbars(
      commands, bars,
      {.surface = canvas,
       .transform = context.transform,
       .synchronized_transform = context.synchronized_transform,
       .alpha = context.alpha,
       .round_cap_cached = context.text_state.round_cap_cached,
       .palette = view.style.palette});
  commands.begin_path(canvas);
  commands.restore(canvas);
  context = outer;
  context.transform_pending = true;
  return result;
}

bool SettingsDropdownOwner::owns_focus(SettingsDropdownFocus focus) noexcept {
  return focus == SettingsDropdownFocus::control ||
         focus == SettingsDropdownFocus::scroll_area ||
         focus == SettingsDropdownFocus::horizontal_scroll_control ||
         focus == SettingsDropdownFocus::vertical_scroll_control;
}

bool SettingsDropdownOwner::advance_popup_keyboard(
    SettingsDropdownFocus focus, bool up, bool down) noexcept {
  if (!owns_focus(focus)) return false;
  if (!state_.hover_initialized) {
    state_.hover_initialized = true;
    state_.hover = state_.selected;
  }
  const auto count = static_cast<std::uint32_t>(options_.size());
  if (up) state_.hover = state_.hover == 0 ? count - 1 : state_.hover - 1;
  if (down) ++state_.hover;
  if (count <= state_.hover) state_.hover = 0;
  return true;
}

SettingsDropdownFocus SettingsDropdownOwner::release_focus(
    SettingsDropdownFocus focus) const noexcept {
  return owns_focus(focus) ? SettingsDropdownFocus::none : focus;
}

}  // namespace florr::client::ui

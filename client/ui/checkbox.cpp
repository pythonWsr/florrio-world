#include "ui/checkbox.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace florr::client::ui {
namespace {

constexpr double kCheckboxRate = -0x1.f6297a3873141p-6;

std::uint8_t color_channel(CheckboxColor color, std::size_t index) noexcept {
  return color[index];
}

float even_quantized(float value) noexcept {
  const float doubled = value + value;
  // Match Wasm's checked i32.trunc path.  The fallback is INT32_MIN,
  // followed by i32.shl 1, which wraps to zero.
  const auto integer =
      doubled < 0x1p31f && doubled > -0x1p31f
          ? static_cast<std::int32_t>(doubled)
          : std::numeric_limits<std::int32_t>::min();
  const auto shifted =
      static_cast<std::uint32_t>(integer) << static_cast<unsigned>(1);
  return static_cast<float>(std::bit_cast<std::int32_t>(shifted));
}

float nonnegative_extent(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

CheckboxConstraints inset_constraints(CheckboxConstraints constraints,
                                     float width, float height) noexcept {
  return {
      .minimum = {
          nonnegative_extent(constraints.minimum.width - width),
          nonnegative_extent(constraints.minimum.height - height),
      },
      .maximum = {
          nonnegative_extent(constraints.maximum.width - width),
          nonnegative_extent(constraints.maximum.height - height),
      },
  };
}

float normalized_channel(std::uint8_t value) noexcept {
  return static_cast<float>(static_cast<double>(value) / 255.0);
}

float alignment_offset(float available, float size,
                       CheckboxAlignment alignment) noexcept {
  switch (alignment) {
    case CheckboxAlignment::center:
      return available * 0.5f - size * 0.5f;
    case CheckboxAlignment::end: return available - size;
    default: return 0.0f;
  }
}

float smaller_extent(float first, float second) noexcept {
  return first < second ? first : second;
}

bool visible_cell(input::Point origin, CheckboxExtent extent,
                  const std::optional<CheckboxClip>& clip) noexcept {
  return !clip ||
         !(clip->left > origin.x + extent.width ||
           clip->left + clip->width < origin.x ||
           clip->top > origin.y + extent.height ||
           clip->top + clip->height < origin.y);
}

input::Affine translated(input::Affine transform,
                         input::Point origin) noexcept {
  transform[4] += transform[0] * origin.x + transform[2] * origin.y;
  transform[5] += transform[1] * origin.x + transform[3] * origin.y;
  return transform;
}

}  // namespace

CheckboxColor CheckboxColorTransform::apply(CheckboxColor source) const noexcept {
  if (grayscale) {
    const double luminance =
        static_cast<double>(source[2]) * 0.0722 +
        (static_cast<double>(source[0]) * 0.2126 +
         static_cast<double>(source[1]) * 0.7152);
    const auto gray = static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(luminance));
    source = {gray, gray, gray};
  }
  if (premultiplied_tint[3] == 0) return source;

  const float remaining_alpha = 1.0f - normalized_channel(premultiplied_tint[3]);
  for (std::size_t channel = 0; channel < source.size(); ++channel) {
    const float component =
        (remaining_alpha * normalized_channel(source[channel]) +
         normalized_channel(premultiplied_tint[channel])) *
        255.0f;
    source[channel] = static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(component));
  }
  return source;
}

CheckboxColor CheckboxPalette::apply(CheckboxColor source) const noexcept {
  source = transform.apply(source);
  return modulate ? modulate(modulation_context, source) : source;
}

bool CheckboxBinding::checked() const noexcept {
  return read ? read(context) : value;
}

bool CheckboxBinding::toggle() noexcept {
  if (!initialized) return false;
  const bool next = !checked();
  if (write && !write(context, next)) return false;
  value = next;
  return true;
}

void update_checkbox_animation(CheckboxAnimation& animation, bool checked,
                               core::ScalarClock clock) noexcept {
  const double target = checked ? 1.0 : 0.0;
  const double now = clock.now();
  const double current = static_cast<double>(animation.progress);

  double exponent;
  if (animation.timestamp_present) {
    // The original narrows (now - previous) to f32 before promoting it.
    const float elapsed = static_cast<float>(now - animation.timestamp);
    exponent = static_cast<double>(elapsed) * kCheckboxRate;
  } else {
    animation.timestamp_present = true;
    exponent = -std::numeric_limits<double>::infinity();
  }
  animation.timestamp = now;

  const double raw = std::expm1(exponent);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = current + (target - current) * weight;
  if (weight > 0.0 && next == current) {
    next = std::nextafter(current, target);
  }
  animation.progress = static_cast<float>(next);
}

CheckboxExtent measure_checkbox_text(CheckboxTextMetrics text) noexcept {
  return {
      text.measured_width + even_quantized(text.font_size * text.outline_ratio),
      static_cast<float>(static_cast<double>(text.font_size) * 1.4),
  };
}

CheckboxLayoutMetrics measure_checkbox_layout(
    const CheckboxLayoutInput& input) noexcept {
  const auto after_indicator = inset_constraints(input.constraints, 35.0f, 0.0f);
  const auto label_constraints = inset_constraints(after_indicator, 5.0f, 0.0f);
  const auto label = measure_checkbox_text(input.label);
  const auto after_label = inset_constraints(label_constraints, label.width, 0.0f);
  const auto attachment_constraints = inset_constraints(after_label, 20.0f, 0.0f);

  // The ordered select also makes an unordered label height choose 35.
  const float height = label.height > 35.0f ? label.height : 35.0f;
  const float fixed_width = label.width + 40.0f + 20.0f;
  const CheckboxExtent minimum{
      fixed_width + attachment_constraints.minimum.width, height};
  const CheckboxExtent maximum{
      fixed_width + attachment_constraints.maximum.width, height};
  const CheckboxExtent attachment_minimum{
      attachment_constraints.minimum.width, 30.0f};
  const CheckboxExtent attachment_maximum{
      attachment_constraints.maximum.width, 30.0f};

  return {
      .size = {minimum, minimum, maximum},
      .indicator = {35.0f, 35.0f},
      .label = label,
      .attachment =
          {attachment_minimum, attachment_minimum, attachment_maximum},
      .label_constraints = label_constraints,
      .attachment_constraints = attachment_constraints,
  };
}

CheckboxRowLayoutMetrics measure_checkbox_row_layout(
    const CheckboxRowLayoutInput& input) noexcept {
  const auto title_text = measure_checkbox_text(input.title);
  auto content_constraints =
      inset_constraints(input.constraints, 40.0f, title_text.height);
  content_constraints = inset_constraints(content_constraints, 0.0f, 20.0f);
  const auto content =
      measure_checkbox_layout({content_constraints, input.label});

  const float title_width = input.constraints.minimum.width < title_text.width
                                ? title_text.width
                                : input.constraints.minimum.width;
  const float available_width =
      input.constraints.minimum.width < input.constraints.maximum.width
          ? input.constraints.maximum.width
          : input.constraints.minimum.width;
  const float positive_title_width = title_width > 0.0f ? title_width : 0.0f;
  const float preferred_width = positive_title_width < available_width
                                    ? available_width
                                    : positive_title_width;
  const float title_height = title_text.height + 0.0f;
  // Unlike the inset f32.max operations, these ordered selects clear NaN.
  const float minimum_width = input.constraints.minimum.width > 0.0f
                                  ? input.constraints.minimum.width
                                  : 0.0f;
  const float maximum_width = input.constraints.maximum.width > 0.0f
                                  ? input.constraints.maximum.width
                                  : 0.0f;

  return {
      .size = {
          {minimum_width,
           title_height + (content.size.minimum.height + 20.0f)},
          {preferred_width,
           title_height + (content.size.preferred.height + 20.0f)},
          {maximum_width,
           title_height + (content.size.maximum.height + 20.0f)},
      },
      .title = {input.constraints.minimum.width, title_text.height},
      .content_constraints = content_constraints,
      .content = content,
  };
}

CheckboxFontBounds checkbox_fallback_font_bounds(float font_size) noexcept {
  return {font_size * -9.0f / 10.0f, (font_size + font_size) / 10.0f};
}

namespace {
void paint_checkbox_text(render::CanvasCommands& commands,
                         const CheckboxCanvasState& state,
                         const CheckboxTextView& view,
                         render::TextMeasurer* measurer = nullptr) noexcept {
  const auto text_extent = measure_checkbox_text(view.metrics);
  const float half_width = text_extent.width * 0.5f;
  const float x = measurer ? half_width : view.left + half_width;
  const auto baseline = [&]() noexcept {
    CheckboxFontBounds bounds;
    if (measurer) {
      const auto measured = measurer->font_bounds(view.metrics.font_size);
      bounds = {measured.top, measured.bottom};
    } else {
      bounds = view.font_bounds.value_or(
          checkbox_fallback_font_bounds(view.metrics.font_size));
    }
    float center = (bounds.top + bounds.bottom) * -0.5f;
    if (measurer) center += 0.0f;
    const float y = static_cast<float>(
        static_cast<double>(center) +
        static_cast<double>(text_extent.height * 0.5f));
    return measurer ? y : view.top + y;
  };

  commands.set_font_size(view.context, view.metrics.font_size);
  if (!state.round_join_cached) {
    commands.set_line_join(view.context, render::LineJoin::round);
  }
  if (!state.round_cap_cached) {
    commands.set_line_cap(view.context, render::LineCap::round);
  }
  commands.set_text_align(view.context, render::TextAlign::center);
  if (measurer)
    commands.set_font_size(view.context, view.metrics.font_size);
  commands.set_line_width(
      view.context, view.metrics.font_size * view.metrics.outline_ratio);
  const auto stroke = view.palette.apply(view.stroke);
  commands.set_stroke_color(view.context, stroke[0], stroke[1], stroke[2]);
  const auto fill = view.palette.apply(view.fill);
  commands.set_fill_color(view.context, fill[0], fill[1], fill[2]);
  if (view.metrics.outline_ratio > 0.0f) {
    commands.stroke_text(view.context, view.text, x, baseline());
  }
  commands.fill_text(view.context, view.text, x, baseline());
  commands.begin_path(view.context);
}
}  // namespace

void render_checkbox_text(render::CanvasCommands& commands,
                          const CheckboxCanvasState& state,
                          const CheckboxTextView& view) noexcept {
  if (view.text.empty()) return;
  commands.save(view.context);
  paint_checkbox_text(commands, state, view);
  commands.restore(view.context);
}

void render_measured_checkbox_text(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    render::TextMeasurer& measurer, render::MeasuredText& text,
    const CheckboxMeasuredTextView& view) noexcept {
  if (text.text().empty()) return;
  commands.save(view.context);
  const auto width = measurer.width(text);
  if (view.pending_transform)
    commands.set_transform(view.context, *view.pending_transform);
  paint_checkbox_text(
      commands, state,
      {.context = view.context,
       .text = text.text(),
       .metrics = {width, text.font_size(), view.outline_ratio},
       .fill = view.fill,
       .stroke = view.stroke,
       .palette = view.palette},
      &measurer);
  commands.restore(view.context);
}

void render_checkbox_title(render::CanvasCommands& commands,
                           const CheckboxCanvasState& state,
                           CheckboxTextView view,
                           float allocated_width) noexcept {
  view.left += allocated_width * 0.5f -
               measure_checkbox_text(view.metrics).width * 0.5f;
  render_checkbox_text(commands, state, view);
}

void render_checkbox_square(render::CanvasCommands& commands,
                            CheckboxCanvasState& state,
                            const CheckboxSquareView& view) noexcept {
  commands.set_line_width(view.context, 4.0f);
  if (!state.round_join_cached) {
    commands.set_line_join(view.context, render::LineJoin::round);
    state.round_join_cached = true;
  }
  commands.begin_path(view.context);
  if (view.pending_transform)
    commands.set_transform(view.context, *view.pending_transform);
  commands.rect(view.context, {-12.5f, -12.5f, 25.0f, 25.0f});
  const auto fill = view.palette.apply(view.palette.box_fill);
  commands.set_fill_color(view.context, color_channel(fill, 0),
                          color_channel(fill, 1), color_channel(fill, 2));
  const auto stroke = view.palette.apply(view.palette.box_stroke);
  commands.set_stroke_color(view.context, color_channel(stroke, 0),
                            color_channel(stroke, 1), color_channel(stroke, 2));
  commands.fill(view.context);
  commands.stroke(view.context);

  const float size = view.progress * 20.0f;
  commands.begin_path(view.context);
  commands.rect(view.context, {-size * 0.5f, -size * 0.5f, size, size});
  const auto inner = view.palette.apply(view.palette.inner_fill);
  commands.set_fill_color(view.context, color_channel(inner, 0),
                          color_channel(inner, 1), color_channel(inner, 2));
  commands.fill(view.context);
}

CheckboxRowPlacement arrange_checkbox_row(
    const CheckboxRowPlacementInput& input) noexcept {
  const auto metrics = measure_checkbox_row_layout(input.layout);
  const float width = metrics.size.minimum.width;
  const float content_width = input.layout.constraints.minimum.width;
  const float content_height = metrics.content.size.minimum.height;
  const auto& content_constraints = metrics.content_constraints.minimum;
  const input::Point title_origin{
      input.origin.x + alignment_offset(width, metrics.title.width,
                                        input.horizontal),
      input.origin.y,
  };
  const input::Point content_origin{
      input.origin.x +
          alignment_offset(width, content_width, input.horizontal) + 20.0f,
      input.origin.y + metrics.title.height + 10.0f,
  };
  const bool content_visible = visible_cell(
      {content_origin.x - 20.0f, content_origin.y - 10.0f},
      {smaller_extent(content_width, input.layout.constraints.minimum.width),
       smaller_extent(content_height + 20.0f,
                      nonnegative_extent(input.layout.constraints.minimum.height -
                                         metrics.title.height))},
      input.clip);
  const auto cell = [&](float x, CheckboxExtent extent,
                        CheckboxExtent constraints) noexcept {
    const input::Point origin{
        content_origin.x + x,
        content_origin.y +
            alignment_offset(content_height, extent.height, input.vertical),
    };
    return CheckboxPlacedCell{
        origin, extent,
        content_visible &&
            visible_cell(origin,
                         {smaller_extent(extent.width, constraints.width),
                          smaller_extent(extent.height, constraints.height)},
                         input.clip),
    };
  };
  return {
      .metrics = metrics,
      .title = {
          title_origin, metrics.title,
          visible_cell(
              title_origin,
              {smaller_extent(metrics.title.width,
                              input.layout.constraints.minimum.width),
               smaller_extent(metrics.title.height,
                              input.layout.constraints.minimum.height)},
              input.clip),
      },
      .indicator = cell(0.0f, metrics.content.indicator, content_constraints),
      .label = cell(40.0f, metrics.content.label,
                    metrics.content.label_constraints.minimum),
      .attachment =
          cell(40.0f + metrics.content.label.width + 20.0f,
               metrics.content.attachment.minimum,
               metrics.content.attachment_constraints.minimum),
  };
}

std::optional<input::Rectangle> render_checkbox_row(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    const CheckboxRowView& view) noexcept {
  const auto& placement = view.placement;
  if (!placement.title.visible && !placement.indicator.visible &&
      !placement.label.visible && !placement.attachment.visible) {
    return {};
  }

  commands.save(view.context);
  commands.set_transform(view.context, view.transform);
  if (placement.title.visible) {
    auto title = view.title;
    title.context = view.context;
    title.left += placement.title.origin.x;
    title.top += placement.title.origin.y;
    render_checkbox_title(commands, state, title, placement.title.extent.width);
  }

  auto local_state = state;
  std::optional<input::Rectangle> hit_region;
  if (placement.indicator.visible) {
    const input::Point center{
        placement.indicator.origin.x + 17.5f,
        placement.indicator.origin.y + 17.5f,
    };
    const auto transform = translated(view.transform, center);
    commands.set_transform(view.context, transform);
    auto indicator = view.indicator;
    indicator.context = view.context;
    render_checkbox_square(commands, local_state, indicator);
    hit_region = input::rectangle(transform, -12.5f, -12.5f, 25.0f, 25.0f);
    commands.set_transform(view.context, view.transform);
  }
  if (placement.label.visible) {
    auto label = view.label;
    label.context = view.context;
    label.left += placement.label.origin.x;
    label.top += placement.label.origin.y;
    render_checkbox_text(commands, local_state, label);
  }
  if (placement.attachment.visible && view.attachment.draw) {
    view.attachment.draw(
        view.attachment.context, commands, view.context,
        translated(view.transform, placement.attachment.origin),
        placement.attachment.extent);
  }
  commands.restore(view.context);
  return hit_region;
}

void register_checkbox(input::InputRegistry& registry, CheckboxControl& control,
                       const input::Rectangle& region) noexcept {
  control.pointer.cursor = input::CursorStyle::pointer;
  registry.register_target(control.pointer, region);
}

bool activate_checkbox(CheckboxControl& control,
                       input::InputGeneration generation) noexcept {
  return activate_checkbox(
      control.binding,
      {control.pointer.pointer.generation,
       control.pointer.pointer.primary_released,
       control.pointer.pointer.released_touches},
      generation);
}

bool activate_checkbox(CheckboxBinding& binding,
                       const CheckboxActivation& activation,
                       input::InputGeneration generation) noexcept {
  if (activation.generation != generation ||
      (!activation.primary_released && activation.completed_touches == 0)) {
    return false;
  }
  return binding.toggle();
}

}  // namespace florr::client::ui

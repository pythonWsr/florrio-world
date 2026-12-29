#include "ui/settings_scrollbars.hpp"

#include "render/canvas_commands.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace florr::client::ui {
namespace {

constexpr double reveal_rate = -0x1.54b21989e4c18p-5;
constexpr double hide_rate = -0x1.9e4b5e24748fcp-8;

float animate(float previous, bool visible, double elapsed) noexcept {
  const double target = visible ? 1.0 : 0.0;
  const double start = previous;
  const double raw =
      std::expm1(elapsed * (target > start ? reveal_rate : hide_rate));
  const double amount = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (target - start) * amount + start;
  if (amount > 0.0 && next == start) next = std::nextafter(start, target);
  return static_cast<float>(next);
}

bool recent_activity(const SettingsScrollMotion& motion,
                     core::ScalarClock clock) noexcept {
  return motion.activity_pending &&
         !(motion.last_activity + 500.0 < clock.now());
}

float fraction(float value) noexcept {
  if (value < 0.0f) return 0.0f;
  if (std::isnan(value)) return value;
  return std::min(value, 1.0f);
}

SettingsScrollbarThumb thumb(
    bool horizontal, float opacity, bool interactive, bool retain_capture,
    float density, const SettingsScrollMotion& motion,
    const SettingsScrollbarFrame& frame) noexcept {
  SettingsScrollbarThumb result{
      .visible = static_cast<double>(opacity) > 0.0001,
      .interactive = interactive,
      .retain_capture = retain_capture,
      .opacity = opacity,
  };
  if (!result.visible) return result;
  const float line_width = density * 8.0f;
  const float half_width = line_width * 0.5f;
  const float margin = frame.padding * density + half_width;
  const float extent =
      horizontal ? frame.viewport.width : frame.viewport.height;
  const float scaled_content =
      motion.scale *
      (horizontal ? frame.content.width : frame.content.height);
  const float displayed = horizontal ? motion.displayed.x : motion.displayed.y;
  const float position = fraction(displayed / scaled_content);
  const float available = 1.0f - position;
  float minimum_length = 0.0f;
  float maximum_length = available;
  if (minimum_length > maximum_length)
    std::swap(minimum_length, maximum_length);
  const float ratio = extent / scaled_content;
  const float capped_ratio =
      maximum_length < ratio ? maximum_length : ratio;
  const float length = minimum_length > ratio ? minimum_length : capped_ratio;
  const float track_length = extent - (margin + margin);
  const float start_distance = position * track_length;
  const float end_distance = (position + length) * track_length;
  const float along_origin = horizontal ? frame.origin.x : frame.origin.y;
  const float cross_end = horizontal ? frame.origin.y + frame.viewport.height
                                     : frame.origin.x + frame.viewport.width;
  const float cross = cross_end - margin;
  const float start = start_distance + (margin + along_origin);
  const float end = end_distance + (margin + along_origin);
  result.line_width = line_width;
  result.track_length = track_length;
  result.start = horizontal ? input::Point{start, cross}
                            : input::Point{cross, start};
  result.end = horizontal ? input::Point{end, cross}
                          : input::Point{cross, end};
  const float hit_start = start_distance + (margin + along_origin);
  result.bounds = horizontal
                      ? CheckboxClip{hit_start, cross - half_width,
                                     track_length * length,
                                     line_width + line_width}
                      : CheckboxClip{cross - half_width, hit_start,
                                     line_width + line_width,
                                     track_length * length};
  return result;
}

const SettingsScrollPointer* find_pointer(
    std::span<const SettingsScrollPointer> pointers,
    SettingsScrollPointerId id) noexcept {
  for (const auto& pointer : pointers)
    if (pointer.id == id) return &pointer;
  return nullptr;
}

void drag(SettingsScrollbar& bar, const SettingsScrollbarThumb& thumb,
          bool horizontal, float density, float content, float& target,
          std::optional<SettingsScrollPointerId> activated,
          std::span<const SettingsScrollPointer> pointers) noexcept {
  if (!thumb.visible || !thumb.interactive) {
    bar.captured.reset();
    return;
  }
  if (bar.captured) {
    if (const auto* pointer = find_pointer(pointers, *bar.captured)) {
      const float current =
          horizontal ? pointer->position.x : pointer->position.y;
      const float previous =
          horizontal ? bar.previous_pointer.x : bar.previous_pointer.y;
      bar.previous_pointer = pointer->position;
      target = ((current - previous) / thumb.track_length) * content * density +
               target;
      return;
    }
    bar.captured.reset();
  }
  if (activated) {
    if (const auto* pointer = find_pointer(pointers, *activated)) {
      bar.captured = pointer->id;
      bar.previous_pointer = pointer->position;
    }
  }
}

void paint_thumb(render::CanvasCommands& commands,
                 const SettingsScrollbarThumb& thumb,
                 const SettingsScrollbarPaint& paint) noexcept {
  if (!thumb.visible) return;
  const auto surface = paint.surface;
  commands.save(surface);
  const double factor = static_cast<double>(thumb.opacity) * 0.2;
  if (factor != 1.0) {
    const double raw = factor * paint.alpha;
    const double alpha =
        raw < 0.0 ? 0.0 : std::isnan(raw) ? raw : std::min(raw, 1.0);
    commands.set_global_alpha(surface, static_cast<float>(alpha));
  }
  commands.set_line_width(surface, thumb.line_width);
  if (!paint.round_cap_cached)
    commands.set_line_cap(surface, render::LineCap::round);
  commands.begin_path(surface);
  using TransformBits = std::array<std::uint32_t, 6>;
  if (std::bit_cast<TransformBits>(paint.transform) !=
      std::bit_cast<TransformBits>(paint.synchronized_transform))
    commands.set_transform(surface, paint.transform);
  commands.move_to(surface, thumb.start.x, thumb.start.y);
  commands.line_to(surface, thumb.end.x, thumb.end.y);
  const auto color = paint.palette.apply({});
  commands.set_stroke_color(surface, color[0], color[1], color[2]);
  commands.stroke(surface);
  commands.begin_path(surface);
  commands.restore(surface);
}

}  // namespace

SettingsScrollbarLayout advance_settings_scrollbars(
    SettingsScrollbars& scrollbars, SettingsScrollMotion& motion,
    const SettingsScrollbarFrame& frame) noexcept {
  const bool horizontal = recent_activity(motion, frame.clock) &&
                          static_cast<double>(motion.maximum_offset.x) > 0.001;
  const bool vertical_recent = recent_activity(motion, frame.clock) &&
                               static_cast<double>(motion.maximum_offset.y) >
                                   0.001;
  const bool vertical = vertical_recent ||
                        (frame.desktop_pointer_available &&
                         static_cast<double>(motion.maximum_offset.y) > 0.001);
  const float density = ui_viewport_scale(
      frame.surface_pixels, frame.render_scale, frame.device);
  scrollbars.horizontal.opacity =
      animate(scrollbars.horizontal.opacity, horizontal, frame.elapsed_ms);
  auto horizontal_thumb =
      thumb(true, scrollbars.horizontal.opacity,
            frame.desktop_pointer_available, vertical, density, motion, frame);
  drag(scrollbars.horizontal, horizontal_thumb, true, density,
       frame.content.width, motion.target.x, frame.activated_horizontal,
       frame.pointers);
  scrollbars.vertical.opacity =
      animate(scrollbars.vertical.opacity, vertical, frame.elapsed_ms);
  auto vertical_thumb =
      thumb(false, scrollbars.vertical.opacity,
            frame.desktop_pointer_available, vertical, density, motion, frame);
  drag(scrollbars.vertical, vertical_thumb, false, density,
       frame.content.height, motion.target.y, frame.activated_vertical,
       frame.pointers);
  return {horizontal_thumb, vertical_thumb};
}

void render_settings_scrollbars(render::CanvasCommands& commands,
                                const SettingsScrollbarLayout& layout,
                                const SettingsScrollbarPaint& paint) noexcept {
  paint_thumb(commands, layout.horizontal, paint);
  paint_thumb(commands, layout.vertical, paint);
}

}  // namespace florr::client::ui

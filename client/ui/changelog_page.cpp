#include "ui/changelog_page.hpp"

#include "core/changelog.hpp"
#include "render/canvas_commands.hpp"
#include "render/vector_icon_path.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace florr::client::ui {
namespace {

constexpr float panel_width = 500.0f;
constexpr float panel_height = 400.0f;
constexpr float panel_left = 10.0f;
constexpr float panel_top = 65.0f;
constexpr float title_baseline = 35.3f;
constexpr float content_left = 12.7f;
constexpr float content_top = 63.0f;
constexpr float content_width = 480.0f;
constexpr float content_viewport_height = 326.4f;
constexpr float close_x = 461.07f;
constexpr float close_y = 13.1f;
constexpr float text_width = 450.0f;
constexpr float first_heading_baseline = 21.5f;
constexpr float heading_font_size = 20.0f;
constexpr float body_font_size = 14.0f;
constexpr float heading_to_body = 31.75f;
constexpr float body_line_advance = 19.6f;
constexpr float section_tail = 67.6f;
constexpr float separator_after_body = 23.7f;
constexpr float closed_offset = -392.0f;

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

input::Affine translated(const input::Affine& parent, float x,
                         float y) noexcept {
  return composed(parent, {1.0f, 0.0f, 0.0f, 1.0f, x, y});
}

input::Affine scaled_translated(const input::Affine& parent, float scale_x,
                                float scale_y, float x, float y) noexcept {
  return composed(parent, {scale_x, 0.0f, 0.0f, scale_y, x, y});
}

input::Affine root_transform(const UiViewport& viewport) noexcept {
  return {viewport.scale, 0.0f, 0.0f, viewport.scale, 0.0f, 0.0f};
}

constexpr std::array<render::VectorIconPathCommand, 12> close_geometry{{
    {render::VectorIconPathVerb::move,
     {-0.3939339816570282f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::line,
     {0.6060659885406494f, 0.3939339816570282f}},
    {render::VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.4378679394721985f,
      0.6499999165534973f, 0.4999999555358887f}},
    {render::VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.562131941318512f,
      0.6060659885406494f, 0.6060659885406494f}},
    {render::VectorIconPathVerb::quadratic,
     {0.562131941318512f, 0.6499999165534973f,
      0.4999999555358887f, 0.6499999165534973f}},
    {render::VectorIconPathVerb::quadratic,
     {0.4378679394721985f, 0.6499999165534973f,
      0.3939339816570282f, 0.6060659885406494f}},
    {render::VectorIconPathVerb::line,
     {-0.6060659885406494f, -0.3939339816570282f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.4378679394721985f,
      -0.6499999165534973f, -0.4999999555358887f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.562131941318512f,
      -0.6060659885406494f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.562131941318512f, -0.6499999165534973f,
      -0.4999999555358887f, -0.6499999165534973f}},
    {render::VectorIconPathVerb::quadratic,
     {-0.4378679394721985f, -0.6499999165534973f,
      -0.3939339816570282f, -0.6060659885406494f}},
    {render::VectorIconPathVerb::close, {}},
}};

void draw_baseline_text(render::CanvasCommands& commands,
                        std::uint32_t surface, const input::Affine& transform,
                        std::string_view text, float font_size, float x,
                        float baseline) noexcept {
  if (text.empty()) return;
  commands.save(surface);
  commands.set_transform(surface, translated(transform, x, baseline));
  commands.set_font_size(surface, font_size);
  commands.set_text_align(surface, render::TextAlign::center);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.set_line_cap(surface, render::LineCap::round);
  commands.set_line_width(surface, font_size * 0.12f);
  commands.set_stroke_color(surface, 0, 0, 0);
  commands.set_fill_color(surface, 255, 255, 255);
  commands.stroke_text(surface, text, 0.0f, 0.0f);
  commands.fill_text(surface, text, 0.0f, 0.0f);
  commands.begin_path(surface);
  commands.restore(surface);
}

bool inside_clip(const CheckboxClip& clip, input::Point point) noexcept {
  return !(point.x < clip.left || point.y < clip.top ||
           point.x > clip.left + clip.width ||
           point.y > clip.top + clip.height);
}

}  // namespace

ChangelogPage::ChangelogPage(render::TextMeasurer& measurer,
                             render::TextMeasurementHost host,
                             core::ScalarClock clock)
    : measurer_(measurer),
      host_(host),
      clock_(clock),
      source_(core::changelog_resource("en_US")) {
  close_.target.id = close_target_id;
  title_ = "Changelog";
  bottom_label_ = "Older changelog entries not available";
}

void ChangelogPage::set_title(std::string_view title) {
  title_ = std::string(title);
}

void ChangelogPage::set_bottom_label(std::string_view text) {
  bottom_label_ = std::string(text);
}

void ChangelogPage::set_source(std::string_view source) {
  source_ = std::string(source);
  layout_dirty_ = true;
  scroll_ = {};
  scrollbars_ = {};
  capture_ = {};
  last_scrollbars_ = {};
}

void ChangelogPage::rebuild_layout() {
  using namespace core;
  const auto document = parse_changelog(source_);
  sections_.clear();
  float y = first_heading_baseline;
  for (const auto& entry : document.entries) {
    Section section;
    section.heading = std::string(entry.date);
    section.heading_baseline = y;
    for (const auto& line : entry.lines) {
      section.paragraphs.emplace_back(line.text, body_font_size);
      auto& paragraph = section.paragraphs.back();
      paragraph.layout(text_width, host_);
    }
    float line_count = 0.0f;
    for (const auto& paragraph : section.paragraphs)
      line_count += static_cast<float>(
          paragraph.lines().empty() ? 1 : paragraph.lines().size());
    const float last_baseline =
        y + heading_to_body +
        static_cast<float>(std::max(line_count - 1.0f, 0.0f)) *
            body_line_advance;
    section.separator_offset = last_baseline + separator_after_body;
    y += line_count * body_line_advance + section_tail;
    sections_.push_back(std::move(section));
  }
  footer_baseline_ = y + body_font_size;
  content_height_ = footer_baseline_ + body_font_size * 1.4f;
  layout_dirty_ = false;
}

void ChangelogPage::advance_scroll(
    const UiViewport& viewport, const input::PointerFrame& pointer,
    input::Point wheel, double delta_ms, UiDevice device, bool interactive,
    input::Point panel_origin) noexcept {
  const float logical_x =
      viewport.scale > 0.0f ? pointer.position.x / viewport.scale : 0.0f;
  const float logical_y =
      viewport.scale > 0.0f ? pointer.position.y / viewport.scale : 0.0f;
  const input::Point viewport_origin{panel_origin.x + content_left,
                                     panel_origin.y + content_top};
  const CheckboxExtent viewport_size{content_width, content_viewport_height};
  const bool inside_viewport =
      logical_x >= viewport_origin.x &&
      logical_x <= viewport_origin.x + viewport_size.width &&
      logical_y >= viewport_origin.y &&
      logical_y <= viewport_origin.y + viewport_size.height;
  const SettingsScrollPointerId pointer_id{
      SettingsScrollPointerId::Kind::mouse, 0};
  const SettingsScrollPointer pointer_entry{pointer_id, {logical_x, logical_y}};
  std::array<SettingsScrollPointer, 1> live{pointer_entry};
  std::span<const SettingsScrollPointer> live_span;
  std::optional<SettingsScrollPointer> sole;
  if (interactive && pointer.primary_down &&
      (inside_viewport || capture_.pointer)) {
    live_span = live;
    sole = pointer_entry;
  }
  const auto movement =
      advance_settings_scroll_capture(capture_, scroll_, {sole, live_span});
  const bool current_input = pointer.primary_down ||
                             pointer.primary_pressed || wheel.x != 0.0f ||
                             wheel.y != 0.0f;
  advance_settings_scroll(
      scroll_,
      {.viewport = viewport_size,
       .content = {content_width, content_height_},
       .elapsed_ms = delta_ms,
       .touch_physics = false,
       .current_input = current_input,
       .direct_pointer_interaction = sole.has_value(),
       .wheel_target = interactive,
       .wheel_delta = wheel.y,
       .pointer_movement = movement,
       .horizontal_scrollbar_dragged =
           scrollbars_.horizontal.captured.has_value(),
       .vertical_scrollbar_dragged =
           scrollbars_.vertical.captured.has_value(),
       .clock = clock_});
  SettingsScrollbarFrame bars{
      .origin = viewport_origin,
      .viewport = viewport_size,
      .content = {content_width, content_height_},
      .surface_pixels = viewport.pixels,
      .render_scale = viewport.scale,
      .device = device,
      .desktop_pointer_available = true,
      .elapsed_ms = delta_ms,
      .clock = clock_,
      .pointers = live_span,
  };
  if (interactive && pointer.primary_pressed) {
    if (inside_clip(last_scrollbars_.horizontal.bounds,
                    {logical_x, logical_y}))
      bars.activated_horizontal = pointer_id;
    if (inside_clip(last_scrollbars_.vertical.bounds,
                    {logical_x, logical_y}))
      bars.activated_vertical = pointer_id;
  }
  last_scrollbars_ =
      advance_settings_scrollbars(scrollbars_, scroll_, bars);
}

void ChangelogPage::frame(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    PageSelection& selection, const UiViewport& viewport, double delta_ms,
    const input::PointerFrame& pointer, input::Point wheel, UiDevice device,
    std::uint32_t surface) {
  if (layout_dirty_) rebuild_layout();
  const bool open = selection.current == changelog_page;
  advance_settings_panel(panel_motion_, static_cast<float>(delta_ms), open);
  if (!settings_panel_visible(panel_motion_)) {
    rendered_ = false;
    return;
  }
  const float alpha =
      std::clamp(static_cast<float>(panel_motion_.alpha), 0.0f, 1.0f);
  const bool interactive = settings_panel_interactive(panel_motion_, open);
  const input::Point panel_origin{
      panel_left + closed_offset * (1.0f - alpha), panel_top};
  advance_scroll(viewport, pointer, wheel, delta_ms, device, interactive,
                 panel_origin);

  const auto root = root_transform(viewport);
  const auto panel = translated(root, panel_origin.x, panel_origin.y);
  const auto content = translated(panel, content_left, content_top);
  const auto content_scrolled =
      translated(content, -scroll_.displayed.x, -scroll_.displayed.y);

  commands.save(surface);
  if (alpha != 1.0f) commands.set_global_alpha(surface, alpha);
  commands.set_transform(surface, panel);
  commands.set_fill_color(surface, 155, 181, 107);
  commands.set_stroke_color(surface, 126, 147, 87);
  commands.set_line_width(surface, 7.0f);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.begin_path(surface);
  commands.rect(surface, {0.0f, 0.0f, panel_width, panel_height});
  commands.fill(surface);
  commands.stroke(surface);

  draw_baseline_text(commands, surface, panel, title_, 24.0f,
                     panel_width * 0.5f, title_baseline);

  const auto colors = button_colors({187, 85, 85}, &close_,
                                    registry.generation(), false);
  const auto close_transform = translated(panel, close_x, close_y);
  commands.begin_path(surface);
  commands.set_transform(surface, close_transform);
  commands.rounded_rect(surface, {-2.0f, -2.0f, 29.0f, 29.0f,
                                  8.0f, 8.0f, 8.0f, 8.0f});
  commands.set_fill_color(surface, colors.border[0], colors.border[1],
                          colors.border[2]);
  commands.fill(surface);
  commands.begin_path(surface);
  commands.rounded_rect(surface, {2.0f, 2.0f, 21.0f, 21.0f,
                                  4.0f, 4.0f, 4.0f, 4.0f});
  commands.set_fill_color(surface, colors.face[0], colors.face[1],
                          colors.face[2]);
  commands.fill(surface);

  std::optional<std::uint32_t> close_path;
  close_path = commands.create_path();
  render::append_vector_icon_path(commands, *close_path, close_geometry);
  commands.set_fill_color(surface, 204, 204, 204);
  auto icon = scaled_translated(panel, 12.5f, 12.5f,
                                close_x + 12.5f, close_y + 12.5f);
  commands.set_transform(surface, icon);
  commands.fill_path(surface, *close_path, render::FillRule::nonzero);
  icon[0] = 0.0f - icon[0];
  icon[1] = 0.0f - icon[1];
  commands.set_transform(surface, icon);
  commands.fill_path(surface, *close_path, render::FillRule::nonzero);
  commands.release_path(*close_path);
  close_path.reset();

  if (interactive) {
    registry.register_target(
        close_.target,
        input::rectangle(close_transform, -2.0f, -2.0f, 29.0f, 29.0f));
    close_.interaction_registered = true;
  }

  // The scrolling viewport is fixed in the panel while text and separators
  // move underneath it.
  commands.save(surface);
  commands.set_transform(surface, content);
  commands.begin_path(surface);
  commands.rect(surface, {0.0f, 0.0f, content_width, content_viewport_height});
  commands.clip(surface);
  commands.set_transform(surface, content_scrolled);

  const float visible_top = scroll_.displayed.y;
  const float visible_bottom = visible_top + content_viewport_height;
  for (const auto& section : sections_) {
    const float separator_y = section.separator_offset;
    if (separator_y < visible_top - body_font_size ||
        section.heading_baseline > visible_bottom + first_heading_baseline)
      continue;
    render::MeasuredText heading(section.heading, heading_font_size);
    const float heading_anchor = measurer_.width(heading) * 0.5f;
    draw_baseline_text(commands, surface, content_scrolled, section.heading,
                       heading_font_size, heading_anchor,
                       section.heading_baseline);
    float baseline = section.heading_baseline + heading_to_body;
    for (const auto& paragraph : section.paragraphs) {
      for (const auto& line : paragraph.lines()) {
        if (baseline >= visible_top - body_font_size &&
            baseline <= visible_bottom + body_font_size) {
          const float anchor = line.measure(measurer_).width * 0.5f;
          draw_baseline_text(commands, surface, content_scrolled,
                             line.text(), body_font_size, anchor, baseline);
        }
        baseline += body_line_advance;
      }
    }
    commands.set_transform(surface, content_scrolled);
    commands.set_stroke_color(surface, 126, 147, 87);
    commands.set_line_width(surface, 7.0f);
    commands.set_line_cap(surface, render::LineCap::butt);
    commands.begin_path(surface);
    commands.move_to(surface, 5.0f, separator_y);
    commands.line_to(surface, 459.0f, separator_y);
    commands.stroke(surface);
  }
  if (footer_baseline_ >= visible_top - body_font_size &&
      footer_baseline_ <= visible_bottom + body_font_size)
    draw_baseline_text(commands, surface, content_scrolled, bottom_label_,
                       body_font_size, content_width * 0.5f, footer_baseline_);
  commands.restore(surface);

  commands.set_transform(surface, root);
  render_settings_scrollbars(
      commands, last_scrollbars_,
      {.surface = surface,
       .transform = root,
       .synchronized_transform = root,
       .alpha = 1.0,
       .round_cap_cached = round_cap_cached_,
       .palette = {}});
  round_cap_cached_ = true;
  commands.restore(surface);

  if (interactive && open) {
    const auto& activation = close_.target.pointer;
    if (activation.generation == registry.generation() &&
        activation.primary_released) {
      (void)dismiss_page(selection, changelog_page);
    }
  }
  rendered_ = true;
}

void ChangelogPage::release(render::CanvasCommands& commands,
                            input::InputRegistry& registry) noexcept {
  if (close_.interaction_registered) registry.forget_target(close_.target);
  close_.interaction_registered = false;
  capture_ = {};
  scrollbars_ = {};
  last_scrollbars_ = {};
  rendered_ = false;
  (void)commands;
}

}  // namespace florr::client::ui

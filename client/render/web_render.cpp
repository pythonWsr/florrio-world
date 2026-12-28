#include "render/web_render.hpp"

#include "render/canvas_commands.hpp"
#include "render/native_path.hpp"
#include "render/web_cache.hpp"
#include "world/web_geometry.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace florr::client::render {

namespace {

WebCache cache;
CanvasCommands commands;
WebRenderCommands output{};
bool path_emitted{};
constexpr std::uint32_t outline_path = 0;

void matrix(std::uint32_t context, float scale, float x, float y) noexcept {
  // Keep the zero products from the native affine composition for nonfinite scales.
  const float zero = scale * 0.0f;
  commands.set_transform(context,
      {scale + zero, 0.0f + zero, 0.0f + zero, scale + zero, x + zero, y + zero});
}

void emit_path() noexcept {
  const auto geometry = world::make_web_geometry();
  std::array<NativePoint, 161> points{};
  for (std::size_t index = 0; index < geometry.point_count; ++index) {
    points[index] = {geometry.points[index].x, geometry.points[index].y};
  }
  const auto outline = stroke_path_round(
      {{points.data(), geometry.point_count},
       {geometry.operations.data(), geometry.operation_count}}, 3.0f);
  const auto flattened = flatten_path_quadratics(outline);
  if (flattened.conic_weights.size()) __builtin_trap();
  commands.create_path(outline_path);
  std::size_t cursor = 0;
  NativePoint first{}, previous{};
  const auto point = [&]() {
    if (cursor >= flattened.points.size()) __builtin_trap();
    return flattened.points[cursor++];
  };
  for (std::size_t index = 0; index < flattened.verbs.size(); ++index) {
    switch (flattened.verbs[index]) {
      case 0:
        first = previous = point();
        commands.path_move_to(outline_path, first.x, first.y);
        break;
      case 1:
        previous = point();
        commands.path_line_to(outline_path, previous.x, previous.y);
        break;
      case 2: {
        const auto control = point();
        previous = point();
        commands.path_quadratic_to(outline_path,
            {control.x, control.y, previous.x, previous.y});
        break;
      }
      case 5:
        if ((previous.x != first.x || previous.y != first.y) &&
            !std::isnan(previous.x) && !std::isnan(previous.y) &&
            !std::isnan(first.x) && !std::isnan(first.y)) {
          commands.path_line_to(outline_path, first.x, first.y);
        }
        commands.path_close(outline_path);
        previous = first;
        break;
      default:
        __builtin_trap();
    }
  }
  if (cursor != flattened.points.size()) __builtin_trap();
  path_emitted = true;
}

void create_surface(const WebCacheSelection& selection, std::uint32_t color) noexcept {
  const auto context = selection.surface;
  const auto surface = commands.create_surface(3, 0, selection.width, selection.height);
  if (surface != context) __builtin_trap();
  commands.set_direction(context, true);
  commands.set_global_alpha(context, 1.0f);
  commands.set_line_width(context, 1.0f);
  commands.set_miter_limit(context, 10.0f);
  commands.set_font_size(context, 10.0f);
  commands.set_image_smoothing(context, true);
  commands.clear_canvas(context);
  commands.save(context);
  constexpr std::array<std::array<std::uint8_t, 3>, 3> palette{{
      {255, 255, 255}, {255, 236, 133}, {41, 242, 229}}};
  commands.set_fill_color(context, palette[color][0], palette[color][1], palette[color][2]);
  if (!path_emitted) emit_path();
  matrix(context, selection.scale, selection.scale * 60.0f, selection.scale * 60.0f);
  commands.fill_path(context, outline_path, FillRule::even_odd);
  commands.begin_path(context);
  commands.restore(context);
}

void composite(const WebCacheSelection& selection) noexcept {
  commands.draw_canvas(0, selection.surface,
      {0.0f, 0.0f, selection.source_width, selection.source_height,
       -60.0f, -60.0f, 120.0f, 120.0f});
}

}  // namespace

const WebRenderCommands& render_web_frame(world::WebAnimationState& animation, float elapsed_ms,
    float radius, double parent_alpha, std::uint8_t value, bool style_visible, bool arriving,
    float root_x, float root_y) noexcept {
  commands.clear();
  world::advance_web_animation(animation, elapsed_ms, radius, parent_alpha, value,
      style_visible, arriving);
  commands.save(0);
  if (static_cast<double>(animation.progress) * 0.5 != 1.0) {
    commands.set_global_alpha(0, animation.main_alpha);
  }
  bool root_matrix_emitted = false;
  const auto draw = [&](std::uint32_t color) {
    const auto selection = cache.select(std::abs(animation.scale), color, false);
    if (!selection.drawable) return;
    if (selection.created) create_surface(selection, color);
    if (!root_matrix_emitted) {
      if (animation.scale != 1.0f || root_x != 0.0f || root_y != 0.0f) {
        matrix(0, animation.scale, root_x == 0.0f ? 0.0f : root_x,
            root_y == 0.0f ? 0.0f : root_y);
      }
      root_matrix_emitted = true;
    }
    composite(selection);
  };
  draw(value & 1);
  if (value & 2) {
    commands.set_global_alpha(0, animation.overlay_alpha);
    draw(2);
  }
  commands.begin_path(0);
  commands.restore(0);
  output = {static_cast<std::uint32_t>(commands.command_size()),
      reinterpret_cast<const std::uint8_t*>(commands.command_data())};
  return output;
}

const WebRenderCommands& render_web_empty_frame() noexcept {
  commands.clear();
  commands.save(0);
  commands.begin_path(0);
  commands.restore(0);
  output = {static_cast<std::uint32_t>(commands.command_size()),
      reinterpret_cast<const std::uint8_t*>(commands.command_data())};
  return output;
}

void reset_web_renderer() noexcept {
  cache.reset();
  commands.reset();
  path_emitted = false;
  output = {};
}

}  // namespace florr::client::render

extern "C" {
__attribute__((export_name("web_render_frame")))
const florr::client::render::WebRenderCommands* web_render_frame(
    florr::client::world::WebAnimationState* animation, float elapsed_ms, float radius,
    double parent_alpha, std::uint32_t value, std::uint32_t style_visible,
    std::uint32_t arriving, float root_x, float root_y) {
  return &florr::client::render::render_web_frame(*animation, elapsed_ms, radius, parent_alpha,
      static_cast<std::uint8_t>(value), style_visible != 0, arriving != 0, root_x, root_y);
}

__attribute__((export_name("web_render_reset")))
void web_render_reset() { florr::client::render::reset_web_renderer(); }
}

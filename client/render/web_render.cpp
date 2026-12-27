#include "render/web_render.hpp"

#include "render/native_path.hpp"
#include "render/web_cache.hpp"
#include "world/web_geometry.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>

namespace florr::client::render {

namespace {

WebCache cache;
std::uint8_t* commands{};
std::uint32_t used{};
std::uint32_t capacity{};
WebRenderCommands output{};
bool path_emitted{};

template <class T>
void append(T value) noexcept {
  if (used > UINT32_MAX - sizeof(T)) __builtin_trap();
  const auto required = used + sizeof(T);
  if (required > capacity) {
    const auto next = capacity ? capacity * 2 : 256;
    if (next < capacity || next < required || next > 1 << 24) __builtin_trap();
    auto* allocation = static_cast<std::uint8_t*>(std::realloc(commands, next));
    if (!allocation) __builtin_trap();
    commands = allocation;
    capacity = next;
  }
  std::memcpy(commands + used, &value, sizeof(T));
  used = required;
}

void operation(std::uint8_t opcode, std::uint32_t context) noexcept {
  append(opcode);
  append(context);
}

void scalar(std::uint8_t opcode, std::uint32_t context, float value) noexcept {
  operation(opcode, context);
  append(value);
}

void matrix(std::uint32_t context, float scale, float x, float y) noexcept {
  operation(6, context);
  // Keep the zero products from the native affine composition for nonfinite scales.
  const float zero = scale * 0.0f;
  for (const float value : {scale + zero, 0.0f + zero, 0.0f + zero, scale + zero,
                           x + zero, y + zero}) append(value);
}

void path_point(std::uint8_t opcode, NativePoint point) noexcept {
  operation(opcode, 0);
  append(point.x);
  append(point.y);
}

void emit_path() noexcept {
  const auto geometry = world::make_web_geometry();
  std::array<NativePoint, 161> points{};
  for (std::size_t index = 0; index < geometry.point_count; ++index) {
    points[index] = {geometry.points[index].x, geometry.points[index].y};
  }
  const auto outline = stroke_path_round({points.data(), geometry.point_count,
      geometry.operations.data(), geometry.operation_count}, 3.0f);
  const auto flattened = flatten_path_quadratics(outline);
  if (flattened.conic_weights.size()) __builtin_trap();
  operation(61, 0);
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
        path_point(63, first);
        break;
      case 1:
        previous = point();
        path_point(64, previous);
        break;
      case 2: {
        const auto control = point();
        previous = point();
        operation(68, 0);
        append(control.x);
        append(control.y);
        append(previous.x);
        append(previous.y);
        break;
      }
      case 5:
        if ((previous.x != first.x || previous.y != first.y) &&
            !std::isnan(previous.x) && !std::isnan(previous.y) &&
            !std::isnan(first.x) && !std::isnan(first.y)) {
          path_point(64, first);
        }
        operation(70, 0);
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
  operation(0, context);
  append(selection.width);
  append(selection.height);
  append<std::uint8_t>(3);
  operation(2, context);
  append<std::uint8_t>(1);
  scalar(25, context, 1.0f);
  scalar(33, context, 1.0f);
  scalar(46, context, 10.0f);
  scalar(42, context, 10.0f);
  operation(52, context);
  append<std::uint8_t>(1);
  operation(17, context);
  operation(3, context);
  constexpr std::array<std::array<std::uint8_t, 3>, 3> palette{{
      {255, 255, 255}, {255, 236, 133}, {41, 242, 229}}};
  operation(21, context);
  for (const auto channel : palette[color]) append(channel);
  if (!path_emitted) emit_path();
  matrix(context, selection.scale, selection.scale * 60.0f, selection.scale * 60.0f);
  operation(10, context);
  append<std::uint32_t>(0);
  append<std::uint8_t>(1);
  operation(14, context);
  operation(4, context);
}

void composite(const WebCacheSelection& selection) noexcept {
  operation(36, 0);
  append(selection.surface);
  for (const float value : {0.0f, 0.0f, selection.source_width, selection.source_height,
                           -60.0f, -60.0f, 120.0f, 120.0f}) append(value);
}

}  // namespace

const WebRenderCommands& render_web_frame(world::WebAnimationState& animation, float elapsed_ms,
    float radius, double parent_alpha, std::uint8_t value, bool style_visible, bool arriving,
    float root_x, float root_y) noexcept {
  used = 0;
  world::advance_web_animation(animation, elapsed_ms, radius, parent_alpha, value,
      style_visible, arriving);
  operation(3, 0);
  if (static_cast<double>(animation.progress) * 0.5 != 1.0) {
    scalar(25, 0, animation.main_alpha);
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
    scalar(25, 0, animation.overlay_alpha);
    draw(2);
  }
  operation(14, 0);
  operation(4, 0);
  output = {used, commands};
  return output;
}

void reset_web_renderer() noexcept {
  cache.reset();
  std::free(commands);
  commands = nullptr;
  used = capacity = 0;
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

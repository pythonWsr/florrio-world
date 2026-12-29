#include "render/vector_icon_renderer.hpp"

#include <bit>

namespace florr::client::render {
namespace {

constexpr float kExtent = 512.0f;

std::uint32_t create_surface(CanvasCommands& commands, std::uint32_t width,
                             std::uint32_t height, bool discardable) noexcept {
  const auto surface = commands.create_surface(discardable, 1, width, height);
  commands.set_direction(surface, true);
  commands.set_global_alpha(surface, 1.0f);
  commands.set_line_width(surface, 1.0f);
  commands.set_miter_limit(surface, 10.0f);
  commands.set_font_size(surface, 10.0f);
  commands.set_image_smoothing(surface, true);
  return surface;
}

VectorIconSurfaceCallbacks surfaces(CanvasCommands& commands) noexcept {
  return {
      &commands,
      [](void* user, std::uint32_t width,
         std::uint32_t height) noexcept -> std::uint32_t {
        return create_surface(*static_cast<CanvasCommands*>(user), width,
                              height, true);
      },
      [](void* user, std::uint32_t surface) noexcept {
        static_cast<CanvasCommands*>(user)->release_surface(surface);
      }};
}

std::array<std::uint8_t, 3> source_color(
    std::array<std::uint8_t, 3> color, bool grayscale) noexcept {
  if (grayscale) {
    const double luminance =
        color[2] * 0x1.27bb2fec56d5dp-4 +
        (color[0] * 0x1.b367a0f9096bcp-3 +
         color[1] * 0x1.6e2eb1c432ca5p-1);
    color.fill(static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(luminance)));
  }
  return color;
}

input::Affine raster_transform(float density) noexcept {
  const float zero = 0.0f;
  const float translated_x = zero + zero + zero;
  const float translated_y = zero + zero + zero;
  const float a = zero + density + zero;
  const float b = zero + zero + density * zero;
  const float c = zero + zero + density * zero;
  const float d = zero + density + zero;
  const float x_zero = translated_x * zero;
  const float y_zero = translated_y * zero;
  return {x_zero + a + c * zero, y_zero + b + d * zero,
          x_zero + a * zero + c, y_zero + b * zero + d,
          translated_x + (a * -zero - zero * c),
          translated_y + (b * -zero - d * zero)};
}

input::Affine drawing_transform(const input::Affine& matrix) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float translated_x = x + (a * 0.0f + c * 0.0f);
  const float translated_y = y + (b * 0.0f + d * 0.0f);
  const float scaled_a = x * 0.0f + (a + c * 0.0f);
  const float scaled_b = y * 0.0f + (b + d * 0.0f);
  const float scaled_c = x * 0.0f + (a * 0.0f + c);
  const float scaled_d = y * 0.0f + (b * 0.0f + d);
  const float x_zero = translated_x * 0.0f;
  const float y_zero = translated_y * 0.0f;
  return {
      x_zero + (scaled_a + scaled_c * 0.0f),
      y_zero + (scaled_b + scaled_d * 0.0f),
      x_zero + (scaled_a * -0.0f + scaled_c),
      y_zero + (scaled_b * -0.0f + scaled_d),
      translated_x + (scaled_a * 0.0f + scaled_c * 0.0f),
      translated_y + (scaled_b * 0.0f + scaled_d * 0.0f),
  };
}

void prepare_matrix(CanvasCommands& commands,
                    VectorIconDrawContext& context) noexcept {
  if (!context.matrix_dirty) return;
  context.matrix_dirty = false;
  auto matrix = context.local;
  if (context.compose) {
    const auto [a, b, c, d, x, y] = context.parent;
    const auto& local = context.local;
    const float zero_x = x * 0.0f;
    const float zero_y = y * 0.0f;
    matrix = {zero_x + (a * local[0] + c * local[1]),
              zero_y + (b * local[0] + d * local[1]),
              zero_x + (a * local[2] + c * local[3]),
              zero_y + (b * local[2] + d * local[3]),
              x + (a * local[4] + c * local[5]),
              y + (b * local[4] + d * local[5])};
  }
  for (std::size_t index = 0; index < matrix.size(); ++index) {
    if (std::bit_cast<std::uint32_t>(matrix[index]) !=
        std::bit_cast<std::uint32_t>(context.cached_matrix[index])) {
      context.cached_matrix = matrix;
      commands.set_transform(context.surface, matrix);
      return;
    }
  }
}

}  // namespace

VectorIconCacheSelection VectorIconRenderer::draw(
    CanvasCommands& commands, VectorIconDrawContext& context,
    bool renderer_mode) noexcept {
  const float density =
      vector_icon_density(context.local, context.density_parent, context.compose);
  const auto selection = cache_.select(density, context.grayscale, renderer_mode,
                                       surfaces(commands));
  if (!selection.drawable) return selection;
  if (selection.created) rasterize(commands, selection, context.grayscale);

  const auto local = context.local;
  context.local = drawing_transform(local);
  context.matrix_dirty = true;
  const auto composite = context.composite;
  if (composite != CompositeOperation::source_over) {
    context.composite = CompositeOperation::source_over;
    commands.set_composite_operation(context.surface, context.composite);
  }
  auto source = selection.surface;
  const auto tint = vector_icon_tint(context.tint, context.tint_strength);
  if (tint) {
    source = create_surface(commands, selection.raster.width,
                            selection.raster.height, false);
    commands.clear_canvas(source);
    commands.draw_canvas(source, selection.surface, 0.0f, 0.0f);
    commands.set_composite_operation(source, CompositeOperation::source_atop);
    if (context.tint_strength != 255) {
      commands.set_global_alpha(source, tint->alpha);
    }
    commands.set_fill_color(source, tint->color[0], tint->color[1],
                            tint->color[2]);
    commands.fill_rect(source, {0.0f, 0.0f,
        static_cast<float>(selection.raster.width),
        static_cast<float>(selection.raster.height)});
  }
  prepare_matrix(commands, context);
  commands.draw_canvas(context.surface, source,
      {0.0f, 0.0f, selection.raster.source_width,
       selection.raster.source_height, 0.0f, 0.0f, kExtent, kExtent});
  if (tint) commands.release_surface(source);
  if (context.composite != composite) {
    context.composite = composite;
    commands.set_composite_operation(context.surface, composite);
  }
  context.local = local;
  context.matrix_dirty = true;
  return selection;
}

void VectorIconRenderer::rasterize(
    CanvasCommands& commands, const VectorIconCacheSelection& selection,
    bool grayscale) noexcept {
  const auto surface = selection.surface;
  commands.clear_canvas(surface);
  commands.save(surface);
  const auto color = source_color(color_, grayscale);
  commands.set_fill_color(surface, color[0], color[1], color[2]);
  if (!path_emitted_) {
    path_ = commands.create_path();
    append_vector_icon_path(commands, path_, geometry_.commands);
    path_emitted_ = true;
  }
  VectorIconDrawContext raster;
  raster.surface = surface;
  raster.local = raster_transform(selection.raster.density);
  raster.matrix_dirty = true;
  prepare_matrix(commands, raster);
  commands.fill_path(surface, path_, geometry_.fill_rule);
  commands.begin_path(surface);
  commands.restore(surface);
}

void VectorIconRenderer::release(CanvasCommands& commands) noexcept {
  cache_.release(surfaces(commands));
  if (path_emitted_) commands.release_path(path_);
  path_ = 0;
  path_emitted_ = false;
}

void VectorIconRenderer::invalidate_surface(std::uint32_t surface) noexcept {
  cache_.invalidate(surface);
}

void VectorIconRenderer::reset() noexcept {
  cache_.reset();
  path_ = 0;
  path_emitted_ = false;
}

}  // namespace florr::client::render

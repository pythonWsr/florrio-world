#include "ui/petal_card_background.hpp"

#include "ui/rarity_palette.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace florr::client::ui {
namespace {

constexpr float kExtent = 82.0f;
constexpr float kLeft = -41.0f;

void prepare_matrix(render::CanvasCommands& commands,
                    PetalCardBackgroundPaint& paint) noexcept {
  if (!paint.affine_dirty) return;
  paint.affine_dirty = false;
  const auto matrix = petal_card_canvas_transform(paint);
  for (std::size_t index = 0; index < matrix.size(); ++index) {
    if (std::bit_cast<std::uint32_t>(matrix[index]) !=
        std::bit_cast<std::uint32_t>(paint.synchronized_transform[index])) {
      paint.synchronized_transform = matrix;
      commands.set_transform(paint.canvas, matrix);
      return;
    }
  }
}

void set_colors(render::CanvasCommands& commands,
                PetalCardBackgroundPaint& paint,
                const PetalCardBackgroundStyle& style) noexcept {
  paint.fill = paint.color_transform.apply(style.fill);
  commands.set_fill_color(paint.canvas, paint.fill[0], paint.fill[1], paint.fill[2]);
  paint.stroke = paint.color_transform.apply(style.stroke);
  commands.set_stroke_color(paint.canvas, paint.stroke[0], paint.stroke[1],
                           paint.stroke[2]);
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
          translated_x + (a * -kLeft - kLeft * c),
          translated_y + (b * -kLeft - d * kLeft)};
}

render::VectorIconRaster raster(float requested) noexcept {
  const float density = static_cast<float>(static_cast<double>(requested) * 1.1);
  const float extent = kExtent * density;
  const float rounded = std::ceil(extent);
  const std::int32_t dimension = std::abs(rounded) < 0x1p31f
      ? static_cast<std::int32_t>(rounded)
      : std::numeric_limits<std::int32_t>::min();
  const auto pixels = static_cast<std::uint32_t>(std::max(dimension, 1));
  return {density, pixels, pixels, extent, extent};
}

std::uint32_t create_surface(render::CanvasCommands& commands,
                             std::uint32_t width, std::uint32_t height,
                             bool discardable) noexcept {
  const auto surface = commands.create_surface(discardable, 1, width, height);
  commands.set_direction(surface, true);
  commands.set_global_alpha(surface, 1);
  commands.set_line_width(surface, 1);
  commands.set_miter_limit(surface, 10);
  commands.set_font_size(surface, 10);
  commands.set_image_smoothing(surface, true);
  return surface;
}

void release_entries(render::CanvasCommands& commands,
                     std::vector<render::VectorIconCacheEntry>& entries) noexcept {
  for (const auto& entry : entries)
    if (entry.valid) commands.release_surface(entry.surface);
  entries.clear();
}

}  // namespace

PetalCardFrameTransforms begin_petal_card_frame(
    render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
    float side) noexcept {
  PetalCardFrameTransforms result{.original = paint.local};
  const auto [a, b, c, d, x, y] = paint.local;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  const float half = side * 0.5f;
  paint.local = {
      zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
      zero_x + (a * 0.0f + c), zero_y + (b * 0.0f + d),
      x + (a * half + half * c), y + (b * half + half * d)};
  paint.affine_dirty = true;
  if (!paint.round_join_cached) {
    paint.round_join_cached = true;
    commands.set_line_join(paint.canvas, render::LineJoin::round);
  }
  result.centered = paint.local;
  const auto [ca, cb, cc, cd, cx, cy] = paint.local;
  const float scale = side / 70.0f;
  const float scaled_zero_x = cx * 0.0f;
  const float scaled_zero_y = cy * 0.0f;
  paint.local = {
      scaled_zero_x + (ca * scale + cc * 0.0f),
      scaled_zero_y + (cb * scale + cd * 0.0f),
      scaled_zero_x + (ca * 0.0f + scale * cc),
      scaled_zero_y + (cb * 0.0f + scale * cd),
      cx + (ca * 0.0f + cc * 0.0f),
      cy + (cb * 0.0f + cd * 0.0f)};
  result.normalized = paint.local;
  return result;
}

input::Affine petal_card_canvas_transform(
    const PetalCardBackgroundPaint& paint) noexcept {
  if (!paint.compose) return paint.local;
  const auto& parent = paint.parent;
  const auto& local = paint.local;
  const float zero_x = parent[4] * 0.0f;
  const float zero_y = parent[5] * 0.0f;
  return {
      zero_x + (parent[0] * local[0] + parent[2] * local[1]),
      zero_y + (parent[1] * local[0] + parent[3] * local[1]),
      zero_x + (parent[0] * local[2] + parent[2] * local[3]),
      zero_y + (parent[1] * local[2] + parent[3] * local[3]),
      parent[4] + (parent[0] * local[4] + parent[2] * local[5]),
      parent[5] + (parent[1] * local[4] + parent[3] * local[5]),
  };
}

void restore_petal_card_frame(
    PetalCardBackgroundPaint& paint,
    const PetalCardFrameTransforms& frame) noexcept {
  paint.local = frame.original;
  paint.affine_dirty = true;
}

void render_petal_card_background_shape(
    render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
    float side) noexcept {
  const float border = side / 12.0f;
  const float extent = side - border;
  const float origin = extent * -0.5f;
  if (paint.fill == paint.stroke) {
    commands.begin_path(paint.canvas);
    prepare_matrix(commands, paint);
    const float radius = border * 0.5f;
    const float outer_origin = origin - radius;
    const float outer_extent = radius + radius + extent;
    commands.rounded_rect(paint.canvas, {outer_origin, outer_origin,
        outer_extent, outer_extent, radius, radius, radius, radius});
    commands.fill(paint.canvas);
    return;
  }
  paint.line_width = border;
  commands.set_line_width(paint.canvas, border);
  if (!paint.round_join_cached) {
    paint.round_join_cached = true;
    commands.set_line_join(paint.canvas, render::LineJoin::round);
  }
  prepare_matrix(commands, paint);
  if (paint.alpha >= 1.0) {
    commands.fill_rect(paint.canvas, {origin, origin, extent, extent});
    prepare_matrix(commands, paint);
    commands.stroke_rect(paint.canvas, {origin, origin, extent, extent});
  } else {
    commands.stroke_rect(paint.canvas, {origin, origin, extent, extent});
    prepare_matrix(commands, paint);
    const float inner_origin = border + side * -0.5f;
    const float inner_extent = side - (border + border);
    commands.fill_rect(paint.canvas,
                       {inner_origin, inner_origin, inner_extent, inner_extent});
  }
}

std::optional<PetalCardBackgroundStyle> petal_card_background_style(
    net::TypeRarity descriptor, bool grayscale) noexcept {
  const auto rarity = rarity_color(descriptor.rarity);
  if (!rarity) return std::nullopt;
  PetalCardBackgroundStyle result{descriptor.rarity, *rarity, {}};
  if (descriptor.type == 0) result = {10, {255, 255, 255}, {}};
  else if (grayscale) result = {11, {119, 119, 119}, {}};
  for (std::size_t channel = 0; channel < result.fill.size(); ++channel) {
    const double scaled = std::sqrt(result.fill[channel] / 255.0) *
                          0x1.cccccccp-1;
    result.stroke[channel] = static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(std::round(scaled * scaled * 255.0)));
  }
  return result;
}

render::VectorIconCacheSelection PetalCardBackgroundRenderer::draw(
    render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
    net::TypeRarity descriptor, bool enabled, bool direct,
    bool renderer_mode) noexcept {
  if (!enabled) return {};
  const auto style = petal_card_background_style(
      descriptor, paint.color_transform.grayscale);
  if (!style) return {};
  if (direct) {
    commands.save(paint.canvas);
    const auto saved = paint;
    paint.local = drawing_transform(paint.local);
    paint.affine_dirty = true;
    set_colors(commands, paint, *style);
    render_petal_card_background_shape(commands, paint, 70);
    paint = saved;
    commands.begin_path(paint.canvas);
    commands.restore(paint.canvas);
    return {.drawable = true};
  }
  auto& category = categories_[style->category];
  if (category.renderer_mode != renderer_mode) {
    release_entries(commands, category.entries);
    category.renderer_mode = renderer_mode;
  }
  const float density = render::vector_icon_density(
      paint.local, paint.density_parent, paint.compose);
  if (kExtent * density < 0.5f) return {};
  std::erase_if(category.entries, [](const auto& entry) { return !entry.valid; });
  auto chosen = render::select_vector_icon_cache_entry(
      category.entries, density, paint.color_transform.grayscale);
  render::VectorIconCacheSelection selection{.drawable = true};
  if (!chosen) {
    selection.created = true;
    selection.raster = raster(density);
    selection.surface = create_surface(
        commands, selection.raster.width, selection.raster.height, true);
    commands.clear_canvas(selection.surface);
    commands.save(selection.surface);
    PetalCardBackgroundPaint temporary{
        .canvas = selection.surface,
        .local = raster_transform(selection.raster.density),
        .affine_dirty = true,
        .color_transform = {.grayscale = paint.color_transform.grayscale}};
    set_colors(commands, temporary, *style);
    render_petal_card_background_shape(commands, temporary, 70);
    commands.begin_path(selection.surface);
    commands.restore(selection.surface);
    category.entries.push_back({selection.surface, selection.raster,
                               paint.color_transform.grayscale, true});
  } else {
    const auto& entry = category.entries[*chosen];
    selection.surface = entry.surface;
    selection.raster = entry.raster;
  }
  const auto local = paint.local;
  paint.local = drawing_transform(local);
  paint.affine_dirty = true;
  const auto composite = paint.composite;
  if (composite != render::CompositeOperation::source_over) {
    paint.composite = render::CompositeOperation::source_over;
    commands.set_composite_operation(paint.canvas, paint.composite);
  }
  auto source = selection.surface;
  const auto& tint_bytes = paint.color_transform.premultiplied_tint;
  const auto tint = render::vector_icon_tint(
      {tint_bytes[0], tint_bytes[1], tint_bytes[2]}, tint_bytes[3]);
  if (tint) {
    source = create_surface(commands, selection.raster.width,
                            selection.raster.height, false);
    commands.clear_canvas(source);
    commands.draw_canvas(source, selection.surface, 0, 0);
    commands.set_composite_operation(source, render::CompositeOperation::source_atop);
    if (tint_bytes[3] != 255) commands.set_global_alpha(source, tint->alpha);
    commands.set_fill_color(source, tint->color[0], tint->color[1], tint->color[2]);
    commands.fill_rect(source, {0, 0, static_cast<float>(selection.raster.width),
                               static_cast<float>(selection.raster.height)});
  }
  prepare_matrix(commands, paint);
  commands.draw_canvas(paint.canvas, source,
      {0, 0, selection.raster.source_width, selection.raster.source_height,
       kLeft, kLeft, kExtent, kExtent});
  if (tint) commands.release_surface(source);
  if (paint.composite != composite) {
    paint.composite = composite;
    commands.set_composite_operation(paint.canvas, composite);
  }
  paint.local = local;
  paint.affine_dirty = true;
  return selection;
}

void PetalCardBackgroundRenderer::invalidate_surface(
    std::uint32_t surface) noexcept {
  for (auto& category : categories_)
    for (auto& entry : category.entries)
      if (entry.surface == surface) entry.valid = false;
}

void PetalCardBackgroundRenderer::release(
    render::CanvasCommands& commands) noexcept {
  for (auto& category : categories_) release_entries(commands, category.entries);
}

void PetalCardBackgroundRenderer::reset() noexcept {
  for (auto& category : categories_) {
    std::vector<render::VectorIconCacheEntry>{}.swap(category.entries);
    category.renderer_mode = false;
  }
}

std::span<const render::VectorIconCacheEntry>
PetalCardBackgroundRenderer::entries(std::uint8_t category) const noexcept {
  if (category >= categories_.size()) return {};
  return categories_[category].entries;
}

}  // namespace florr::client::ui

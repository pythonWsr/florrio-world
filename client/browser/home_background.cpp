#include "browser/home_background.hpp"

#include "assets/tiles/grass_paths.hpp"
#include "render/vector_icon_path.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <random>
#include <utility>

namespace florr::client::browser {
namespace {

constexpr float tile_size = 512.0f;
constexpr std::int32_t raster_tile_size = 512;

bool empty(HomeBackgroundBounds bounds) noexcept {
  return bounds.left >= bounds.right || bounds.top >= bounds.bottom;
}

bool contains(HomeBackgroundBounds bounds, std::int32_t x,
              std::int32_t y) noexcept {
  return x >= bounds.left && x < bounds.right && y >= bounds.top &&
         y < bounds.bottom;
}

HomeBackgroundBounds intersect(HomeBackgroundBounds first,
                               HomeBackgroundBounds second) noexcept {
  return {std::max(first.left, second.left), std::max(first.top, second.top),
          std::min(first.right, second.right),
          std::min(first.bottom, second.bottom)};
}

std::optional<std::int32_t> tile_coordinate(float value, bool upper) noexcept {
  const float coordinate = upper ? std::ceil(value / tile_size)
                                 : std::floor(value / tile_size);
  if (!(std::abs(coordinate) < 0x1p+31f)) return std::nullopt;
  return static_cast<std::int32_t>(coordinate);
}

std::optional<ui::PixelExtent> raster_extent(
    HomeBackgroundBounds bounds) noexcept {
  const auto width = (static_cast<std::int64_t>(bounds.right) - bounds.left) *
                     raster_tile_size;
  const auto height = (static_cast<std::int64_t>(bounds.bottom) - bounds.top) *
                      raster_tile_size;
  if (width <= 0 || height <= 0 ||
      width > std::numeric_limits<std::int32_t>::max() ||
      height > std::numeric_limits<std::int32_t>::max())
    return std::nullopt;
  return ui::PixelExtent{static_cast<std::int32_t>(width),
                         static_cast<std::int32_t>(height)};
}

}  // namespace

std::uint32_t HomeBackground::tile_seed(std::int32_t x,
                                       std::int32_t y) noexcept {
  constexpr std::uint32_t multiplier = 1540483477;
  const auto mix = [](std::uint32_t value) {
    value *= multiplier;
    return (value ^ (value >> 24)) * multiplier;
  };
  std::uint32_t seed =
      (mix(static_cast<std::uint32_t>(y)) ^ std::uint32_t{3733933224u}) *
          multiplier ^
      mix(static_cast<std::uint32_t>(x));
  seed = (seed ^ (seed >> 13)) * multiplier;
  return seed ^ (seed >> 15);
}

std::uint8_t HomeBackground::tile_variant(std::int32_t x,
                                         std::int32_t y) noexcept {
  // The recovered engine is ranlux24: carry lags 10/24 and discard block 223/23.
  // libc++'s distribution retains the original independent-bits selection.
  std::ranlux24 engine(tile_seed(x, y));
  return static_cast<std::uint8_t>(
      std::uniform_int_distribution<std::uint32_t>{0, 3}(engine));
}

void HomeBackground::advance(double now_ms, float delta_ms) noexcept {
  if (!std::isfinite(now_ms) || !std::isfinite(delta_ms)) return;
  position_.x = static_cast<float>(
      static_cast<double>(delta_ms * 100.0f) / 1000.0 +
      static_cast<double>(position_.x));
  position_.y = static_cast<float>(
      std::sin(std::fmod((now_ms - origin_ms_) * 0.0004,
                        2.0 * std::numbers::pi)) *
      200.0);
}

void HomeBackground::initialize_surface(render::CanvasCommands& commands,
                                        std::uint32_t surface) noexcept {
  commands.set_direction(surface, true);
  commands.set_global_alpha(surface, 1.0f);
  commands.set_line_width(surface, 1.0f);
  commands.set_miter_limit(surface, 10.0f);
  commands.set_font_size(surface, 10.0f);
  commands.set_image_smoothing(surface, true);
  commands.clear_canvas(surface);
}

void HomeBackground::ensure_surface(render::CanvasCommands& commands,
                                    Surface& surface,
                                    ui::PixelExtent extent) noexcept {
  if (!surface.id) {
    surface.id =
        commands.create_surface(1, 1, extent.width, extent.height);
    initialize_surface(commands, *surface.id);
  } else if (surface.width != extent.width || surface.height != extent.height) {
    commands.resize_canvas(*surface.id, extent.width, extent.height);
    initialize_surface(commands, *surface.id);
  } else {
    commands.clear_canvas(*surface.id);
  }
  surface.width = extent.width;
  surface.height = extent.height;
}

void HomeBackground::draw_tile(render::CanvasCommands& commands,
                               std::uint32_t surface, std::int32_t x,
                               std::int32_t y, float raster_x,
                               float raster_y) noexcept {
  const auto variant = tile_variant(x, y);
  const auto tile = assets::grass_tiles[variant];
  for (std::size_t index = 0; index < tile.size(); ++index) {
    const auto& shape = tile[index];
    auto& path = paths_[variant][index];
    if (index == 0 || shape.fill != tile[index - 1].fill)
      commands.set_fill_color(surface, shape.fill[0], shape.fill[1],
                              shape.fill[2]);
    if (!path) {
      path = commands.create_path();
      render::append_vector_icon_path(commands, *path, shape.path);
    }
    if (index == 0)
      commands.set_transform(surface,
                             {2.0f, 0.0f, 0.0f, 2.0f, raster_x, raster_y});
    commands.fill_path(surface, *path, render::FillRule::nonzero);
  }
  ++rasterized_tiles_;
}

void HomeBackground::update_cache(render::CanvasCommands& commands,
                                  HomeBackgroundBounds next,
                                  ui::PixelExtent extent,
                                  double now_ms) noexcept {
  if (cache_.id && next == bounds_) return;
  auto overlap = cache_.id ? intersect(bounds_, next) : HomeBackgroundBounds{};
  if (empty(overlap)) {
    ensure_surface(commands, cache_, extent);
    allocation_epoch_ms_ = now_ms;
  } else {
    const bool shrink =
        now_ms - allocation_epoch_ms_ > 1000.0 &&
        (static_cast<std::int64_t>(cache_.width) > extent.width + tile_size ||
         static_cast<std::int64_t>(cache_.height) > extent.height + tile_size);
    const bool replace = cache_.width < extent.width ||
                         cache_.height < extent.height || shrink;
    if (replace) ensure_surface(commands, scratch_, extent);
    const auto destination = replace ? *scratch_.id : *cache_.id;
    if (!replace)
      commands.set_composite_operation(destination,
                                       render::CompositeOperation::copy);
    commands.reset_transform(destination);
    const float source_x =
        static_cast<float>(overlap.left - bounds_.left) * tile_size;
    const float source_y =
        static_cast<float>(overlap.top - bounds_.top) * tile_size;
    const float width =
        static_cast<float>(overlap.right - overlap.left) * tile_size;
    const float height =
        static_cast<float>(overlap.bottom - overlap.top) * tile_size;
    const float destination_x =
        static_cast<float>(overlap.left - next.left) * tile_size;
    const float destination_y =
        static_cast<float>(overlap.top - next.top) * tile_size;
    commands.draw_canvas(destination, *cache_.id,
                         {source_x, source_y, width, height, destination_x,
                          destination_y, width, height});
    if (replace) {
      std::swap(cache_, scratch_);
      allocation_epoch_ms_ = now_ms;
    } else {
      commands.set_composite_operation(destination,
                                       render::CompositeOperation::source_over);
    }
  }
  for (auto y = next.top; y < next.bottom; ++y) {
    for (auto x = next.left; x < next.right; ++x) {
      if (contains(overlap, x, y)) continue;
      draw_tile(commands, *cache_.id, x, y,
                static_cast<float>(x - next.left) * tile_size,
                static_cast<float>(y - next.top) * tile_size);
    }
  }
  bounds_ = next;
}

void HomeBackground::render(render::CanvasCommands& commands,
                            std::uint32_t target,
                            const ui::UiViewport& viewport, double now_ms,
                            float delta_ms) noexcept {
  rasterized_tiles_ = 0;
  advance(now_ms, delta_ms);
  if (viewport.logical.width <= 0 || viewport.logical.height <= 0 ||
      !(viewport.scale > 0.0f) || !std::isfinite(viewport.scale))
    return;
  const float half_width =
      static_cast<float>(static_cast<double>(viewport.logical.width) * 0.5);
  const float half_height =
      static_cast<float>(static_cast<double>(viewport.logical.height) * 0.5);
  const auto left = tile_coordinate(position_.x - half_width, false);
  const auto right = tile_coordinate(position_.x + half_width, true);
  const auto top = tile_coordinate(position_.y - half_height, false);
  const auto bottom = tile_coordinate(position_.y + half_height, true);
  if (!left || !right || !top || !bottom) return;
  const HomeBackgroundBounds next{*left, *top, *right, *bottom};
  const auto extent = raster_extent(next);
  if (!extent) return;
  update_cache(commands, next, *extent, now_ms);
  const float destination_x = static_cast<float>(
      static_cast<double>(half_width) +
      static_cast<double>(tile_size * static_cast<float>(next.left) -
                          position_.x));
  const float destination_y = static_cast<float>(
      static_cast<double>(half_height) +
      static_cast<double>(tile_size * static_cast<float>(next.top) -
                          position_.y));
  commands.save(target);
  commands.set_transform(target, {viewport.scale, 0.0f, 0.0f, viewport.scale,
                                  0.0f, 0.0f});
  commands.draw_canvas(target, *cache_.id,
                       {0.0f, 0.0f, static_cast<float>(extent->width),
                        static_cast<float>(extent->height), destination_x,
                        destination_y, static_cast<float>(extent->width),
                        static_cast<float>(extent->height)});
  commands.restore(target);
}

void HomeBackground::release(render::CanvasCommands& commands) noexcept {
  for (auto& tile : paths_) {
    for (auto& path : tile) {
      if (path) commands.release_path(*path);
      path.reset();
    }
  }
  for (auto* surface : {&cache_, &scratch_}) {
    if (surface->id) commands.release_surface(*surface->id);
    *surface = {};
  }
  bounds_ = {};
  allocation_epoch_ms_ = 0.0;
  rasterized_tiles_ = 0;
}

void HomeBackground::reset(render::CanvasCommands& commands,
                           double origin_ms) noexcept {
  release(commands);
  position_ = {};
  origin_ms_ = origin_ms;
}

}  // namespace florr::client::browser

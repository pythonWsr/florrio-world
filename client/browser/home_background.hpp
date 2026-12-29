#pragma once

#include "render/canvas_commands.hpp"
#include "ui/viewport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace florr::client::browser {

struct HomeBackgroundPosition {
  float x{};
  float y{};
};

struct HomeBackgroundBounds {
  std::int32_t left{};
  std::int32_t top{};
  std::int32_t right{};
  std::int32_t bottom{};

  bool operator==(const HomeBackgroundBounds&) const = default;
};

// The title scene's scrolling, coordinate-seeded grass background.
// Handles belong to the supplied CanvasCommands runtime until release/reset.
class HomeBackground {
 public:
  HomeBackground() noexcept = default;
  HomeBackground(const HomeBackground&) = delete;
  HomeBackground& operator=(const HomeBackground&) = delete;

  void set_time_origin(double origin_ms) noexcept { origin_ms_ = origin_ms; }
  void advance(double now_ms, float delta_ms) noexcept;
  void render(render::CanvasCommands& commands, std::uint32_t target,
              const ui::UiViewport& viewport, double now_ms,
              float delta_ms) noexcept;
  void release(render::CanvasCommands& commands) noexcept;
  void reset(render::CanvasCommands& commands,
             double origin_ms = 0.0) noexcept;

  [[nodiscard]] HomeBackgroundPosition position() const noexcept {
    return position_;
  }
  [[nodiscard]] HomeBackgroundBounds cache_bounds() const noexcept {
    return bounds_;
  }
  [[nodiscard]] ui::PixelExtent cache_allocation() const noexcept {
    return {cache_.width, cache_.height};
  }
  [[nodiscard]] std::size_t rasterized_tiles() const noexcept {
    return rasterized_tiles_;
  }

  [[nodiscard]] static std::uint32_t tile_seed(std::int32_t x,
                                              std::int32_t y) noexcept;
  [[nodiscard]] static std::uint8_t tile_variant(std::int32_t x,
                                                std::int32_t y) noexcept;

 private:
  struct Surface {
    std::optional<std::uint32_t> id{};
    std::int32_t width{};
    std::int32_t height{};
  };

  static void initialize_surface(render::CanvasCommands& commands,
                                 std::uint32_t surface) noexcept;
  static void ensure_surface(render::CanvasCommands& commands, Surface& surface,
                             ui::PixelExtent extent) noexcept;
  void draw_tile(render::CanvasCommands& commands, std::uint32_t surface,
                 std::int32_t x, std::int32_t y, float raster_x,
                 float raster_y) noexcept;
  void update_cache(render::CanvasCommands& commands,
                    HomeBackgroundBounds next, ui::PixelExtent extent,
                    double now_ms) noexcept;

  std::array<std::array<std::optional<std::uint32_t>, 18>, 4> paths_{};
  Surface cache_{};
  Surface scratch_{};
  HomeBackgroundBounds bounds_{};
  HomeBackgroundPosition position_{};
  double origin_ms_{};
  double allocation_epoch_ms_{};
  std::size_t rasterized_tiles_{};
};

}  // namespace florr::client::browser

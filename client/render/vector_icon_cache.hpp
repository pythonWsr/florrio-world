#pragma once

#include "input/rectangle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace florr::client::render {

// The density parent is distinct from the parent used to flush Canvas transforms.
float vector_icon_density(const input::Affine& local,
                          const input::Affine& density_parent,
                          bool compose) noexcept;

struct VectorIconRaster {
  float density{};
  std::uint32_t width{};
  std::uint32_t height{};
  float source_width{};
  float source_height{};
};

VectorIconRaster vector_icon_raster(float requested_density) noexcept;

struct VectorIconTint {
  float alpha{};
  std::array<std::uint8_t, 3> color{};
};

std::optional<VectorIconTint> vector_icon_tint(
    std::array<std::uint8_t, 3> tint, std::uint8_t strength) noexcept;

struct VectorIconCacheEntry {
  std::uint32_t surface{};
  VectorIconRaster raster{};
  bool grayscale{};
  bool valid{};
};

std::optional<std::size_t> select_vector_icon_cache_entry(
    std::span<const VectorIconCacheEntry> entries, float requested_density,
    bool grayscale) noexcept;

struct VectorIconCacheSelection {
  bool drawable{};
  bool created{};
  std::uint32_t surface{};
  VectorIconRaster raster{};
};

struct VectorIconSurfaceCallbacks {
  void* user{};
  std::uint32_t (*create)(void*, std::uint32_t width,
                          std::uint32_t height) noexcept{};
  void (*release)(void*, std::uint32_t surface) noexcept{};
};

// Selection metadata only. The caller owns rasterization, tint composition,
// usage timestamps, and the shared surface eviction list.
class VectorIconCache {
 public:
  VectorIconCacheSelection select(
      float requested_density, bool grayscale, bool renderer_mode,
      const VectorIconSurfaceCallbacks& surfaces) noexcept;

  // An external surface owner has already released this surface.
  void invalidate(std::uint32_t surface) noexcept;
  void release(const VectorIconSurfaceCallbacks& surfaces) noexcept;

  // Pair with resetting the host's surface allocator, not with a live renderer.
  void reset() noexcept;

  std::span<const VectorIconCacheEntry> entries() const noexcept {
    return entries_;
  }

 private:
  std::vector<VectorIconCacheEntry> entries_{};
  bool renderer_mode_{};
};

}  // namespace florr::client::render

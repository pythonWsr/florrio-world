#include "render/vector_icon_cache.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace florr::client::render {
namespace {

constexpr float kExtent = 512.0f;
constexpr double kMinimumDensityRatio = 0x1.aaa64c2f837b5p-1;
constexpr double kMaximumDensityRatio = 0x1.6db8bac710cb3p+0;
constexpr double kNewDensityRatio = 0x1.199999999999ap+0;

std::uint32_t raster_dimension(float density) noexcept {
  const float rounded = std::ceil(kExtent * density);
  const std::int32_t dimension =
      std::abs(rounded) < 0x1p31f
          ? static_cast<std::int32_t>(rounded)
          : std::numeric_limits<std::int32_t>::min();
  return static_cast<std::uint32_t>(std::max(dimension, 1));
}

}  // namespace

float vector_icon_density(const input::Affine& local,
                          const input::Affine& density_parent,
                          bool compose) noexcept {
  float a = local[0];
  float b = local[1];
  float c = local[2];
  float d = local[3];
  if (compose) {
    const auto& parent = density_parent;
    const float zero_x = parent[4] * 0.0f;
    const float zero_y = parent[5] * 0.0f;
    // WAT adds the two products before the zeroed translation.
    a = zero_x + (parent[0] * local[0] + parent[2] * local[1]);
    b = zero_y + (parent[1] * local[0] + parent[3] * local[1]);
    c = zero_x + (parent[0] * local[2] + parent[2] * local[3]);
    d = zero_y + (parent[1] * local[2] + parent[3] * local[3]);
  }
  a = std::abs(a);
  b = std::abs(b);
  c = std::abs(c);
  d = std::abs(d);
  const float second = c > b ? c : b;
  const float first = d > a ? d : a;
  return first < second ? second : first;
}

VectorIconRaster vector_icon_raster(float requested_density) noexcept {
  const float density = static_cast<float>(
      static_cast<double>(requested_density) * kNewDensityRatio);
  const auto dimension = raster_dimension(density);
  const float source_extent = kExtent * density;
  return {density, dimension, dimension, source_extent, source_extent};
}

std::optional<VectorIconTint> vector_icon_tint(
    std::array<std::uint8_t, 3> tint, std::uint8_t strength) noexcept {
  if (strength == 0) return std::nullopt;
  VectorIconTint result{
      static_cast<float>(static_cast<double>(strength) / 255.0), {}};
  const float compensation =
      static_cast<float>(255.0 / static_cast<double>(strength));
  for (std::size_t index = 0; index < tint.size(); ++index) {
    const float scaled = compensation * static_cast<float>(tint[index]);
    const float clamped = scaled < 255.0f ? scaled : 255.0f;
    result.color[index] = static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(clamped));
  }
  return result;
}

std::optional<std::size_t> select_vector_icon_cache_entry(
    std::span<const VectorIconCacheEntry> entries, float requested_density,
    bool grayscale) noexcept {
  const double promoted = static_cast<double>(requested_density);
  const float minimum =
      static_cast<float>(promoted * kMinimumDensityRatio);
  const float maximum =
      static_cast<float>(promoted * kMaximumDensityRatio);
  const double preferred_maximum = promoted * kNewDensityRatio;
  std::optional<std::size_t> chosen;
  int chosen_rank = 0;
  for (std::size_t index = 0; index < entries.size(); ++index) {
    const auto& entry = entries[index];
    const float density = entry.raster.density;
    if (!entry.valid || entry.grayscale != grayscale || density < minimum ||
        density > maximum) {
      continue;
    }
    const int rank = requested_density <= density
                         ? preferred_maximum >= static_cast<double>(density)
                               ? 2
                               : 1
                         : 0;
    if (!chosen || rank > chosen_rank ||
        (rank == chosen_rank &&
         density > entries[*chosen].raster.density)) {
      chosen = index;
      chosen_rank = rank;
    }
  }
  return chosen;
}

VectorIconCacheSelection VectorIconCache::select(
    float requested_density, bool grayscale, bool renderer_mode,
    const VectorIconSurfaceCallbacks& surfaces) noexcept {
  if (renderer_mode_ != renderer_mode) {
    release(surfaces);
    renderer_mode_ = renderer_mode;
  }
  if (kExtent * requested_density < 0.5f) return {};
  std::erase_if(entries_,
                [](const VectorIconCacheEntry& entry) { return !entry.valid; });
  const auto chosen =
      select_vector_icon_cache_entry(entries_, requested_density, grayscale);
  if (chosen) {
    const auto& entry = entries_[*chosen];
    return {true, false, entry.surface, entry.raster};
  }
  if (!surfaces.create) __builtin_trap();
  const auto raster = vector_icon_raster(requested_density);
  const auto surface =
      surfaces.create(surfaces.user, raster.width, raster.height);
  entries_.push_back({surface, raster, grayscale, true});
  return {true, true, surface, raster};
}

void VectorIconCache::invalidate(std::uint32_t surface) noexcept {
  for (auto& entry : entries_) {
    if (entry.surface == surface) entry.valid = false;
  }
}

void VectorIconCache::release(
    const VectorIconSurfaceCallbacks& surfaces) noexcept {
  for (const auto& entry : entries_) {
    if (!entry.valid) continue;
    if (!surfaces.release) __builtin_trap();
    surfaces.release(surfaces.user, entry.surface);
  }
  entries_.clear();
}

void VectorIconCache::reset() noexcept {
  std::vector<VectorIconCacheEntry>{}.swap(entries_);
  renderer_mode_ = false;
}

}  // namespace florr::client::render

#include "render/web_cache.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace florr::client::render {
namespace {

std::uint32_t cache_size(float scale) noexcept {
  const float rounded = std::ceil(120.0f * scale);
  const std::int32_t size = std::abs(rounded) < 0x1p31f
      ? static_cast<std::int32_t>(rounded) : INT32_MIN;
  return static_cast<std::uint32_t>(std::max(size, 1));
}

}  // namespace

const WebCacheSelection& WebCache::select(float scale, std::uint32_t color, bool grayscale) noexcept {
  if (color >= entries_.size()) __builtin_trap();
  selection_ = {};
  if (120.0f * scale < 0.5f) return selection_;
  auto& entries = entries_[color];
  std::uint32_t remaining = 0;
  for (std::uint32_t index = 0; index < entries.count; ++index) {
    if (entries.data[index].valid) entries.data[remaining++] = entries.data[index];
  }
  entries.count = remaining;
  const float minimum = static_cast<float>(static_cast<double>(scale) * 0x1.aaa64c2f837b5p-1);
  const float maximum = static_cast<float>(static_cast<double>(scale) * 0x1.6db8bac710cb3p+0);
  const double new_scale = static_cast<double>(scale) * 0x1.199999999999ap+0;
  Entry* chosen = nullptr;
  int chosen_rank = 0;
  for (std::uint32_t index = 0; index < entries.count; ++index) {
    auto& entry = entries.data[index];
    if (entry.grayscale != grayscale || entry.scale < minimum || entry.scale > maximum) continue;
    const int rank = scale <= entry.scale ? new_scale >= entry.scale ? 2 : 1 : 0;
    if (!chosen || rank > chosen_rank || (rank == chosen_rank && entry.scale > chosen->scale)) {
      chosen = &entry;
      chosen_rank = rank;
    }
  }
  if (!chosen) {
    if (entries.count == entries.capacity) {
      constexpr auto maximum_capacity = std::numeric_limits<std::size_t>::max() / sizeof(Entry);
      if (entries.capacity > maximum_capacity / 2) __builtin_trap();
      const auto capacity = entries.capacity ? entries.capacity * 2 : 4;
      auto* data = static_cast<Entry*>(std::realloc(entries.data, capacity * sizeof(Entry)));
      if (!data) __builtin_trap();
      entries.data = data;
      entries.capacity = capacity;
    }
    const float cached_scale = static_cast<float>(new_scale);
    chosen = &entries.data[entries.count++];
    *chosen = {next_surface_++, cache_size(cached_scale), cached_scale, grayscale, true};
    selection_.created = 1;
  }
  selection_.drawable = 1;
  selection_.surface = chosen->surface;
  selection_.width = chosen->size;
  selection_.height = chosen->size;
  selection_.scale = chosen->scale;
  selection_.source_width = 120.0f * chosen->scale;
  selection_.source_height = 120.0f * chosen->scale;
  return selection_;
}

void WebCache::reset() noexcept {
  for (auto& entries : entries_) {
    std::free(entries.data);
    entries = {};
  }
  next_surface_ = 1;
  selection_ = {};
}

void WebCache::invalidate(std::uint32_t surface) noexcept {
  for (auto& entries : entries_) {
    for (std::uint32_t index = 0; index < entries.count; ++index) {
      auto& entry = entries.data[index];
      if (entry.surface == surface) entry.valid = false;
    }
  }
}

}  // namespace florr::client::render

namespace {
florr::client::render::WebCache cache;
}

extern "C" {
__attribute__((export_name("web_cache_select")))
const florr::client::render::WebCacheSelection* web_cache_select(
    float scale, std::uint32_t color, std::uint32_t grayscale) {
  return &cache.select(scale, color, grayscale != 0);
}

__attribute__((export_name("web_cache_reset")))
void web_cache_reset() { cache.reset(); }

__attribute__((export_name("web_cache_invalidate")))
void web_cache_invalidate(std::uint32_t surface) { cache.invalidate(surface); }
}

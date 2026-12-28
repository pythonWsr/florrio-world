#include "render/web_cache.hpp"

#include <algorithm>
#include <cmath>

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
  std::erase_if(entries, [](const Entry& entry) { return !entry.valid; });
  const float minimum = static_cast<float>(static_cast<double>(scale) * 0x1.aaa64c2f837b5p-1);
  const float maximum = static_cast<float>(static_cast<double>(scale) * 0x1.6db8bac710cb3p+0);
  const double new_scale = static_cast<double>(scale) * 0x1.199999999999ap+0;
  Entry* chosen = nullptr;
  int chosen_rank = 0;
  for (auto& entry : entries) {
    if (entry.grayscale != grayscale || entry.scale < minimum || entry.scale > maximum) continue;
    const int rank = scale <= entry.scale ? new_scale >= entry.scale ? 2 : 1 : 0;
    if (!chosen || rank > chosen_rank || (rank == chosen_rank && entry.scale > chosen->scale)) {
      chosen = &entry;
      chosen_rank = rank;
    }
  }
  if (!chosen) {
    const float cached_scale = static_cast<float>(new_scale);
    entries.push_back(
        {next_surface_++, cache_size(cached_scale), cached_scale, grayscale, true});
    chosen = &entries.back();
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
    std::vector<Entry>{}.swap(entries);
  }
  next_surface_ = 1;
  selection_ = {};
}

void WebCache::invalidate(std::uint32_t surface) noexcept {
  for (auto& entries : entries_) {
    for (auto& entry : entries) {
      if (entry.surface == surface) entry.valid = false;
    }
  }
}

}  // namespace florr::client::render

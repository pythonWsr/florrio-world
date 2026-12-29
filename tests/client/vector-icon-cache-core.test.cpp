#include "render/vector_icon_cache.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace florr::client;

namespace {

using render::VectorIconCacheEntry;

VectorIconCacheEntry entry(float density, bool grayscale = false,
                          bool valid = true) {
  return {0, {density, 1, 1, 0.0f, 0.0f}, grayscale, valid};
}

void density() {
  constexpr input::Affine identity{1, 0, 0, 1, 0, 0};
  assert(render::vector_icon_density({-2, 3, -4, 1, 30, 40}, identity,
                                     false) == 4.0f);
  assert(render::vector_icon_density({1, 0, 0, 1, 30, 40},
                                     {2, 3, 4, 5, 100, 200}, true) == 5.0f);
  assert(render::vector_icon_density({2, 3, 4, 5, 30, 40},
                                     {6, 7, 8, 9, 100, 200}, true) == 73.0f);
  const float infinity = std::numeric_limits<float>::infinity();
  const float nan = std::numeric_limits<float>::quiet_NaN();
  assert(render::vector_icon_density({2, 3, 4, 5, infinity, nan},
                                     identity, false) == 5.0f);
  assert(std::isnan(render::vector_icon_density(identity,
                                               {1, 0, 0, 1, infinity, 0},
                                               true)));
  assert(std::isnan(render::vector_icon_density({nan, 1, 2, 3, 0, 0},
                                               identity, false)));
  assert(render::vector_icon_density({1, nan, 2, 3, 0, 0},
                                     identity, false) == 3.0f);
  assert(render::vector_icon_density({1, 2, nan, 3, 0, 0},
                                     identity, false) == 3.0f);
  assert(render::vector_icon_density({1, 2, 3, nan, 0, 0},
                                     identity, false) == 3.0f);
}

void selection() {
  const std::array candidates{
      entry(0.9f), entry(1.4f), entry(1.05f), entry(1.0f), entry(1.09f)};
  assert(render::select_vector_icon_cache_entry(candidates, 1.0f, false) == 4);
  assert(!render::select_vector_icon_cache_entry(candidates, 1.0f, true));
  const std::array above{entry(1.2f), entry(1.4f), entry(1.3f)};
  assert(render::select_vector_icon_cache_entry(above, 1.0f, false) == 1);
  const std::array below{entry(0.9f), entry(0.99f), entry(0.95f)};
  assert(render::select_vector_icon_cache_entry(below, 1.0f, false) == 1);
  const std::array rejected{entry(1.05f, true), entry(1.0f, false, false),
                            entry(0.8f), entry(1.5f)};
  assert(!render::select_vector_icon_cache_entry(rejected, 1.0f, false));
  const float minimum = static_cast<float>(0x1.aaa64c2f837b5p-1);
  const float maximum = static_cast<float>(0x1.6db8bac710cb3p+0);
  const std::array boundary{entry(minimum), entry(maximum)};
  assert(render::select_vector_icon_cache_entry(boundary, 1.0f, false) == 1);
  const std::array outside{
      entry(std::nextafter(minimum, 0.0f)),
      entry(std::nextafter(maximum, 2.0f))};
  assert(!render::select_vector_icon_cache_entry(outside, 1.0f, false));
  const std::array preferred_boundary{entry(1.1f), entry(1.0f)};
  // float(1.1) is just larger than the original double threshold.
  assert(render::select_vector_icon_cache_entry(
             preferred_boundary, 1.0f, false) == 1);
  const std::array equal{entry(1.0f), entry(1.0f)};
  assert(render::select_vector_icon_cache_entry(equal, 1.0f, false) == 0);
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const std::array unordered{entry(nan), entry(1.0f)};
  assert(render::select_vector_icon_cache_entry(unordered, nan, false) == 0);
}

void raster_and_tint() {
  const auto ordinary = render::vector_icon_raster(1.0f);
  assert(ordinary.density == static_cast<float>(1.1));
  assert(ordinary.width == 564 && ordinary.height == 564);
  assert(ordinary.source_width == ordinary.density * 512.0f);
  assert(ordinary.source_height == ordinary.source_width);
  const auto composed = render::vector_icon_raster(
      render::vector_icon_density({2, 3, 4, 5, 30, 40},
                                   {6, 7, 8, 9, 100, 200}, true));
  assert(std::bit_cast<std::uint32_t>(composed.density) == 0x42a0999a);
  assert(composed.width == 41114 && composed.height == 41114);
  for (const float value :
       {0.0f, -1.0f, std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN()}) {
    const auto raster = render::vector_icon_raster(value);
    assert(raster.width == 1 && raster.height == 1);
  }
  assert(!render::vector_icon_tint({1, 2, 3}, 0));
  const auto opaque = *render::vector_icon_tint({1, 128, 255}, 255);
  assert(opaque.alpha == 1.0f);
  assert((opaque.color == std::array<std::uint8_t, 3>{1, 128, 255}));
  const auto partial = *render::vector_icon_tint({1, 128, 255}, 128);
  assert(partial.alpha == static_cast<float>(128.0 / 255.0));
  assert((partial.color == std::array<std::uint8_t, 3>{1, 255, 255}));
  const auto smallest = *render::vector_icon_tint({0, 1, 2}, 1);
  assert((smallest.color == std::array<std::uint8_t, 3>{0, 255, 255}));
}

struct Surfaces {
  struct Created {
    std::uint32_t id;
    std::uint32_t width;
    std::uint32_t height;
  };
  std::uint32_t next{};
  std::vector<Created> created;
  std::vector<std::uint32_t> released;

  render::VectorIconSurfaceCallbacks callbacks() noexcept {
    return {
        this,
        [](void* user, std::uint32_t width,
           std::uint32_t height) noexcept -> std::uint32_t {
          auto& self = *static_cast<Surfaces*>(user);
          const auto id = self.next++;
          self.created.push_back({id, width, height});
          return id;
        },
        [](void* user, std::uint32_t id) noexcept {
          static_cast<Surfaces*>(user)->released.push_back(id);
        }};
  }
};

void ownership() {
  render::VectorIconCache cache;
  Surfaces surfaces;
  const auto callbacks = surfaces.callbacks();
  assert(!cache.select(0.0f, false, false, callbacks).drawable);
  assert(surfaces.created.empty());
  const float threshold = 0.5f / 512.0f;
  assert(!cache.select(std::nextafter(threshold, 0.0f), false, false,
                       callbacks).drawable);
  const auto tiny = cache.select(threshold, false, false, callbacks);
  assert(tiny.drawable && tiny.created && tiny.raster.width == 1);
  const auto first = cache.select(1.0f, false, false, callbacks);
  assert(first.drawable && first.created && first.surface == 1);
  const auto reused = cache.select(1.0f, false, false, callbacks);
  assert(reused.drawable && !reused.created && reused.surface == first.surface);
  const auto gray = cache.select(1.0f, true, false, callbacks);
  assert(gray.created && gray.surface == 2);
  cache.invalidate(first.surface);
  assert(surfaces.released.empty());
  const auto replacement = cache.select(1.0f, false, false, callbacks);
  assert(replacement.created && replacement.surface == 3);
  assert(cache.entries().size() == 3);
  const auto mode = cache.select(1.0f, false, true, callbacks);
  assert(mode.created && mode.surface == 4);
  assert((surfaces.released == std::vector<std::uint32_t>{0, 2, 3}));
  cache.invalidate(mode.surface);
  cache.release(callbacks);
  assert(cache.entries().empty() && surfaces.released.size() == 3);
  const auto live = cache.select(1.0f, false, true, callbacks);
  cache.release(callbacks);
  assert(surfaces.released.back() == live.surface);
  const auto before_reset = surfaces.released.size();
  cache.select(1.0f, false, true, callbacks);
  cache.reset();
  assert(cache.entries().empty());
  assert(surfaces.released.size() == before_reset);
  cache.select(1.0f, false, false, callbacks);
  const auto before_hidden = surfaces.released.size();
  assert(!cache.select(0.0f, false, true, callbacks).drawable);
  assert(surfaces.released.size() == before_hidden + 1);
}

}  // namespace

int main() {
  density();
  selection();
  raster_and_tint();
  ownership();
}

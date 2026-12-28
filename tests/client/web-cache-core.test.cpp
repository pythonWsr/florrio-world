#include "render/web_cache.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

using florr::client::render::WebCache;

namespace {

void selection_and_ownership() {
  WebCache cache;
  assert(!cache.select(0.0f, 0, false).drawable);
  assert(!cache.select(0.004f, 0, false).drawable);
  const auto first = cache.select(1.0f, 0, false);
  assert(first.drawable && first.created && first.surface == 1);
  assert(first.width == 132 && first.height == 132);
  assert(first.scale == 1.1f);
  assert(first.source_width == 120.0f * first.scale);
  assert(first.source_height == first.source_width);

  const auto reused = cache.select(1.0f, 0, false);
  assert(reused.drawable && !reused.created && reused.surface == first.surface);
  const auto grayscale = cache.select(1.0f, 0, true);
  assert(grayscale.created && grayscale.surface == 2);
  const auto other_color = cache.select(1.0f, 1, false);
  assert(other_color.created && other_color.surface == 3);
  cache.invalidate(first.surface);
  const auto replacement = cache.select(1.0f, 0, false);
  assert(replacement.created && replacement.surface == 4);
  assert(cache.select(1.0f, 0, true).surface == grayscale.surface);
  assert(cache.select(1.0f, 1, false).surface == other_color.surface);

  cache.reset();
  const auto reset = cache.select(1.0f, 0, false);
  assert(reset.created && reset.surface == 1);
  cache.reset();
  cache.reset();
  assert(!cache.select(0.0f, 0, false).drawable);
}

void growth_and_selection_rank() {
  WebCache cache;
  for (std::uint32_t index = 0; index < 64; ++index) {
    const auto scale = std::ldexp(1.0f, static_cast<int>(index));
    const auto created = cache.select(scale, 2, false);
    assert(created.created && created.surface == index + 1);
    const auto reused = cache.select(scale, 2, false);
    assert(!reused.created && reused.surface == created.surface);
  }
  cache.invalidate(32);
  assert(cache.select(std::ldexp(1.0f, 31), 2, false).created);
  cache.reset();
  const auto low = cache.select(1.0f, 0, false);
  const auto high = cache.select(1.5f, 0, false);
  assert(high.created);
  assert(cache.select(1.0f, 0, false).surface == low.surface);
  assert(cache.select(1.5f, 0, false).surface == high.surface);
}

void exceptional_scales() {
  WebCache cache;
  const auto infinite = cache.select(std::numeric_limits<float>::infinity(),
                                     0, false);
  assert(infinite.drawable && infinite.created && infinite.width == 1);
  const auto nan = cache.select(std::numeric_limits<float>::quiet_NaN(), 1, false);
  assert(nan.drawable && nan.created && nan.width == 1);
  assert(std::isnan(nan.scale));
}

}  // namespace

int main() {
  selection_and_ownership();
  growth_and_selection_rank();
  exceptional_scales();
}

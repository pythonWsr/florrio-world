#include "core/visual_constants.hpp"

#include <cassert>
#include <cstdint>
#include <initializer_list>

using florr::client::core::VisualType;
using florr::client::core::visual_flag_71;
using florr::client::core::visual_flag_72;
using florr::client::core::visual_flag_74;
using florr::client::core::visual_is_72;
using florr::client::core::visual_scale_10_or_20;
using florr::client::core::visual_scale_150_or_60;
using florr::client::core::visual_scale_15_or_25;
using florr::client::core::visual_scale_30_or_10;
using florr::client::core::visual_scale_30_or_15;
using florr::client::core::visual_scale_50_or_25;

namespace {

void visual_selectors_match_frozen_thresholds() {
  for (const auto value : {std::uint8_t{59}, std::uint8_t{60},
                           std::uint8_t{61}, std::uint8_t{62},
                           std::uint8_t{255}}) {
    const bool low = static_cast<std::uint8_t>(value - 59u) < 2;
    const VisualType type{value};
    assert(visual_scale_30_or_10(type) == (low ? 30.0f : 10.0f));
    assert(visual_scale_50_or_25(type) == (low ? 50.0f : 25.0f));
  }

  assert(visual_flag_71(VisualType{71}) == 2.0f);
  assert(visual_flag_72(VisualType{71}) == 0.0f);
  assert(visual_flag_74(VisualType{71}) == 0.0f);
  assert(visual_flag_72(VisualType{72}) == 2.0f);
  assert(visual_is_72(VisualType{72}));
  assert(visual_scale_30_or_15(VisualType{72}) == 30.0f);
  assert(visual_flag_74(VisualType{74}) == 2.0f);
  assert(visual_scale_15_or_25(VisualType{74}) == 15.0f);
  assert(visual_scale_150_or_60(VisualType{74}) == 60.0f);
}

void visual_bitmask_uses_unsigned_wrapping() {
  for (std::uint32_t value = 0; value < 256; ++value) {
    const auto shifted = static_cast<std::uint8_t>(value - 23u);
    const bool selected = shifted <= 16u &&
                          ((114689u >> shifted) & 1u) != 0;
    assert(visual_scale_10_or_20(VisualType{static_cast<std::uint8_t>(value)}) ==
           (selected ? 20.0f : 10.0f));
  }
}

}  // namespace

int main() {
  visual_selectors_match_frozen_thresholds();
  visual_bitmask_uses_unsigned_wrapping();
}

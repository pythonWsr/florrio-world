#pragma once

#include <cstdint>

namespace florr::client::world {

struct WebAnimationState {
  float progress;
  float phase_ms;
  float scale;
  float main_alpha;
  float overlay_alpha;
};

void advance_web_animation(WebAnimationState& state, float elapsed_ms, float radius,
                           double parent_alpha, std::uint8_t value,
                           bool style_visible, bool arriving) noexcept;

}  // namespace florr::client::world

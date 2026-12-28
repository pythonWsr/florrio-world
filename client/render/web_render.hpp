#pragma once

#include "world/web_animation.hpp"

#include <cstdint>

namespace florr::client::render {

struct WebRenderCommands {
  std::uint32_t bytes;
  const std::uint8_t* data;
};

const WebRenderCommands& render_web_frame(world::WebAnimationState& animation, float elapsed_ms,
    float radius, double parent_alpha, std::uint8_t value, bool style_visible, bool arriving,
    float root_x, float root_y) noexcept;
const WebRenderCommands& render_web_empty_frame() noexcept;
void reset_web_renderer() noexcept;

}  // namespace florr::client::render

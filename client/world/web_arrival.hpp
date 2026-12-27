#pragma once

namespace florr::client::world {

// Milliseconds are promoted from the original f32 frame input. Progress is
// rounded back to f32 after each update, not only when the animation finishes.
[[nodiscard]] float advance_web_arrival(float progress, float elapsed_ms,
                                       bool style_visible, bool arriving) noexcept;

}  // namespace florr::client::world

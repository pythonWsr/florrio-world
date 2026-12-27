#include "world/web_animation.hpp"

#include "world/web_arrival.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::world {
namespace {

double alpha_product(double alpha, double factor) noexcept {
  if (factor == 1.0) return alpha;
  const double product = alpha * factor;
  return product < 0.0 ? 0.0 : std::min(product, 1.0);
}

}  // namespace

void advance_web_animation(WebAnimationState& state, float elapsed_ms, float radius,
                           double parent_alpha, std::uint8_t value,
                           bool style_visible, bool arriving) noexcept {
  state.progress = advance_web_arrival(state.progress, elapsed_ms, style_visible, arriving);
  state.scale = static_cast<float>(static_cast<double>(state.progress) * radius / 50.0);
  const double main = alpha_product(parent_alpha, static_cast<double>(state.progress) * 0.5);
  state.main_alpha = static_cast<float>(main);
  state.overlay_alpha = 0.0f;
  if (value & 2) {
    state.phase_ms += elapsed_ms;
    const float oscillation = static_cast<float>(
        std::cos(static_cast<double>(state.phase_ms) * 0.01) * -0.5 + 0.5);
    state.overlay_alpha = static_cast<float>(
        alpha_product(main, static_cast<double>(oscillation) * 0.5 + 0.25));
  }
}

}  // namespace florr::client::world

extern "C" __attribute__((export_name("web_animation_step")))
void web_animation_step(florr::client::world::WebAnimationState* state, float elapsed_ms,
                        float radius, double parent_alpha, std::uint32_t value,
                        std::uint32_t style_visible, std::uint32_t arriving) {
  florr::client::world::advance_web_animation(*state, elapsed_ms, radius, parent_alpha,
      static_cast<std::uint8_t>(value), style_visible != 0, arriving != 0);
}

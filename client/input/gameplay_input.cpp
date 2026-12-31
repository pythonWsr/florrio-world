#include "gameplay_input.hpp"

namespace florr::client::input {

std::uint8_t gameplay_rotation_control(float setting) noexcept {
  if (!(setting >= 0.0f)) return 0;
  const float clamped = setting < 1.0f ? setting : 1.0f;
  return static_cast<std::uint8_t>(clamped * 255.0f);
}

bool GameplayInputPublication::due(const GameplayInputSample& sample,
                                   double now_ms, bool force) const noexcept {
  if (force || pending) return true;
  const bool changed = sample.buttons != previous.buttons ||
                       sample.angle != previous.angle ||
                       sample.distance != previous.distance ||
                       sample.rotation_control != previous.rotation_control ||
                       sample.zoom != previous.zoom;
  return changed && (!sent_once || now_ms - last_publication_ms > 30.0);
}

void GameplayInputPublication::record(const GameplayInputSample& sample,
                                      double now_ms) noexcept {
  previous = sample;
  last_publication_ms = now_ms;
  sent_once = true;
  pending = false;
}

}  // namespace florr::client::input

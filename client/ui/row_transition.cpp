#include "ui/row_transition.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

float approach(float progress, double target, float elapsed_ms,
               double rate) noexcept {
  const double current = static_cast<double>(progress);
  const double raw = std::expm1(static_cast<double>(elapsed_ms) * -rate);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (target - current) * weight + current;
  if (weight > 0.0 && next == current) {
    next = std::nextafter(current, target);
  }
  return static_cast<float>(next);
}

}  // namespace

void RowTransition::update(bool visible, double delta_ms,
                           RowTransitionTiming timing) noexcept {
  const float target = visible ? 1.0f : 0.0f;
  if (!initialized) {
    initialized = true;
    layout = target;
    visual = target;
    return;
  }
  const bool prompt = timing == RowTransitionTiming::title_prompt;
  const double visual_rate =
      prompt ? 0x1.5ea03163d2cb2p-6 : 0x1.c260105f69a1cp-5;
  const double layout_rate =
      prompt ? 0x1.8600503bf58c7p-5 : 0x1.6e26234af5fe9p-4;
  const float elapsed = static_cast<float>(delta_ms);
  if (visible) {
    if (static_cast<double>(layout) > 0.9999) {
      layout = 1.0f;
      visual = approach(visual, 1.0, elapsed, visual_rate);
    } else {
      layout = approach(layout, 1.0, elapsed, layout_rate);
    }
  } else if (static_cast<double>(visual) > 0.0001) {
    visual = approach(visual, 0.0, elapsed, visual_rate);
  } else {
    visual = 0.0f;
    layout = approach(layout, 0.0, elapsed, layout_rate);
  }
}

}  // namespace florr::client::ui

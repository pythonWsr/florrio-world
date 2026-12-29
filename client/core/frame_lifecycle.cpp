#include "core/frame_lifecycle.hpp"

#include <cmath>

namespace florr::client::core {

namespace {

bool complete(const FrameHooks& hooks) noexcept {
  return hooks.update_surface && hooks.dispatch_input && hooks.render &&
         hooks.flush;
}

}  // namespace

FrameTiming frame_timing(double sample_ms, double previous_sample_ms) noexcept {
  const auto difference = sample_ms - previous_sample_ms;
  const auto elapsed =
      std::isnan(difference) ? difference : std::fmax(difference, 0.0);
  return {sample_ms, elapsed, static_cast<float>(elapsed)};
}

bool FrameLifecycle::seed(double previous_sample_ms) noexcept {
  if (in_frame_ || scheduled_) return false;
  previous_sample_ms_ = previous_sample_ms;
  initialized_ = true;
  return true;
}

FrameStatus FrameLifecycle::frame(double sample_ms,
                                  const FrameHooks& hooks) noexcept {
  if (in_frame_) return FrameStatus::reentrant;
  if (!initialized_) return FrameStatus::uninitialized;
  if (!complete(hooks)) return FrameStatus::missing_hook;
  in_frame_ = true;
  const auto timing = frame_timing(sample_ms, previous_sample_ms_);
  hooks.update_surface(hooks.context, timing);
  hooks.dispatch_input(hooks.context, timing);
  hooks.render(hooks.context, timing);
  hooks.flush(hooks.context, timing);
  if (hooks.finish_input) hooks.finish_input(hooks.context, timing);
  previous_sample_ms_ = sample_ms;
  in_frame_ = false;
  return FrameStatus::completed;
}

FrameStatus FrameLifecycle::start(double previous_sample_ms,
                                  double first_sample_ms,
                                  const FrameHooks& hooks,
                                  const MainLoopInstaller& installer) noexcept {
  if (in_frame_) return FrameStatus::reentrant;
  if (scheduled_) return FrameStatus::already_scheduled;
  if (!complete(hooks) || !installer.install) return FrameStatus::missing_hook;
  seed(previous_sample_ms);
  const auto result = frame(first_sample_ms, hooks);
  if (result != FrameStatus::completed) return result;
  scheduled_ = true;
  installer.install(installer.context);
  return FrameStatus::completed;
}

}  // namespace florr::client::core

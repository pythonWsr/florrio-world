#include "browser/snapshot_playback.hpp"

namespace florr::client::browser {

std::optional<double> advance_snapshot_playback(
    SnapshotPlaybackState& state, std::uint32_t queued,
    double frame_now) noexcept {
  if (!queued) return std::nullopt;
  if (queued <= 2 && state.active &&
      frame_now - state.applied_ms < 0x1.8f9999999999ap+5)
    return std::nullopt;
  if (state.active) {
    if (!(static_cast<double>(queued) * 50.0 + state.applied_ms < frame_now)) {
      state.applied_ms += 50.0;
      if (!(state.applied_ms > frame_now)) return state.applied_ms;
    }
  } else {
    state.active = true;
  }
  state.applied_ms = frame_now;
  return state.applied_ms;
}

}  // namespace florr::client::browser

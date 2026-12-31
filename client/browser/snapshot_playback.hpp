#pragma once

#include <cstdint>
#include <optional>

namespace florr::client::browser {

struct SnapshotPlaybackState {
  bool active{};
  double applied_ms{};
};

// Call once per queued snapshot, with the current remaining queue count and a
// frame clock captured before consumption. An empty result leaves it queued.
[[nodiscard]] std::optional<double> advance_snapshot_playback(
    SnapshotPlaybackState& state, std::uint32_t queued,
    double frame_now) noexcept;

}  // namespace florr::client::browser

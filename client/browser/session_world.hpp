#pragma once

#include "browser/session_frame.hpp"
#include "browser/snapshot_playback.hpp"
#include "world/camera.hpp"
#include "world/transform_owner.hpp"
#include "world/map_resource.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <unordered_map>
#include <vector>

namespace florr::client::browser {

// Owns the recovered portion of a logical session's world-frame state. Socket
// callbacks and the main frame run the same queued playback schedule.
class SessionWorldOwner {
 public:
  SessionWorldOwner(net::HomeWorld& world, core::ScalarClock clock,
                    net::HomeWorldSnapshotObserver observer = {}) noexcept;
  ~SessionWorldOwner();
  SessionWorldOwner(const SessionWorldOwner&) = delete;
  SessionWorldOwner& operator=(const SessionWorldOwner&) = delete;

  void reset(std::uint32_t generation, std::uint32_t epoch = 0) noexcept;
  // A higher wire epoch rebuilds the registry and clears pending snapshots,
  // but retains this logical owner's playback time and scene transition.
  void replace_epoch(std::uint32_t epoch) noexcept;
  void queue_snapshot(std::vector<std::byte> frame);
  void observe_transition(net::HomeConnectionPhase phase, bool warp_active,
                          double delta_ms) noexcept;
  void consume_snapshots();
  void begin_world_frame() noexcept;
  void sample_wire_camera() noexcept;
  void advance_root_scene() noexcept;

  [[nodiscard]] const SessionFrameState& frame_state() const noexcept {
    return frame_.state();
  }
  [[nodiscard]] const SessionSceneLatches& latches() const noexcept {
    return latches_;
  }
  [[nodiscard]] const ui::HomeSceneGateInput& root_scene_gate() const noexcept {
    return root_scene_gate_;
  }
  [[nodiscard]] const net::HomeWorldSnapshotResult& last_snapshot() const noexcept {
    return last_snapshot_;
  }
  [[nodiscard]] bool has_consumed_snapshot() const noexcept {
    return consumed_snapshots_ != 0;
  }
  [[nodiscard]] std::uint64_t consumed_snapshots() const noexcept {
    return consumed_snapshots_;
  }
  [[nodiscard]] std::size_t queued_snapshots() const noexcept {
    return snapshots_.size();
  }
  [[nodiscard]] std::size_t queued_bytes() const noexcept { return queued_bytes_; }
  [[nodiscard]] std::size_t camera_owner_count() const noexcept {
    return cameras_.size();
  }
  [[nodiscard]] const world::TransformOwner& transforms() const noexcept {
    return transforms_;
  }
  [[nodiscard]] const world::TransformPose* resolve_transform(
      world::EntityHandle handle, const world::TransformOwnerView& view) noexcept;
  [[nodiscard]] bool transform_parent_rejected() const noexcept {
    return transform_parent_rejected_;
  }
  [[nodiscard]] const world::MapResourcePool& maps() const noexcept {
    return maps_;
  }
  [[nodiscard]] std::optional<world::MapIdentity> first_map() const noexcept {
    return maps_.first_identity();
  }
  [[nodiscard]] const SnapshotPlaybackState& playback() const noexcept {
    return playback_;
  }
  // These are interpolated wire coordinates, not the final followed/clamped/
  // shaken world camera. No scene renderer may mistake them for that owner.
  [[nodiscard]] std::optional<world::CameraPose> wire_camera() const noexcept {
    return wire_camera_;
  }
  [[nodiscard]] std::optional<std::uint32_t> wire_camera_view() const noexcept {
    return wire_camera_view_;
  }

 private:
  static void view_updated(void*, std::uint32_t, net::WorldViewField,
                           const net::WorldViewState&,
                           net::WorldViewUpdateMode) noexcept;
  static void view_removed(void*, std::uint32_t) noexcept;
  static void transform_installed(void*, std::uint32_t,
                                  std::uint32_t) noexcept;
  static void transform_changed(void*, std::uint32_t, net::WorldTransformField,
                                const net::WorldTransformState&) noexcept;
  static void transform_parent(void*, std::uint32_t, std::uint32_t) noexcept;
  static void transform_removed(void*, std::uint32_t) noexcept;
  static void map_installed(void*, std::uint32_t) noexcept;
  static void map_changed(void*, std::uint32_t, std::uint32_t, std::uint16_t,
                          std::uint32_t) noexcept;
  static void map_removed(void*, std::uint32_t) noexcept;
  [[nodiscard]] core::ScalarClock animation_clock() noexcept;

  net::HomeWorld& world_;
  core::ScalarClock clock_;
  net::HomeWorldSnapshotObserver snapshot_observer_;
  std::unordered_map<std::uint32_t, world::CameraWireAnimation> cameras_;
  world::TransformOwner transforms_;
  world::MapResourcePool maps_;
  std::deque<std::vector<std::byte>> snapshots_;
  SnapshotPlaybackState playback_;
  std::optional<double> snapshot_time_;
  SessionFrameOwner frame_;
  SessionSceneLatches latches_{};
  ui::HomeSceneGateInput root_scene_gate_{};
  net::HomeWorldSnapshotResult last_snapshot_{};
  std::optional<world::CameraPose> wire_camera_;
  std::optional<std::uint32_t> wire_camera_view_;
  std::size_t queued_bytes_{};
  std::uint64_t consumed_snapshots_{};
  std::uint32_t generation_{};
  bool transform_parent_rejected_{};
};

}  // namespace florr::client::browser

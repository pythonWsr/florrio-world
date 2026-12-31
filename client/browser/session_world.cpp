#include "browser/session_world.hpp"

#include <utility>

namespace florr::client::browser {

SessionWorldOwner::SessionWorldOwner(net::HomeWorld& world,
                                     core::ScalarClock clock,
                                     net::HomeWorldSnapshotObserver observer) noexcept
    : world_(world), clock_(clock), snapshot_observer_(observer) {
  world_.set_view_observer({this, &view_updated, &view_removed});
  world_.set_transform_observer({this, &transform_installed, &transform_changed,
                                 &transform_parent, &transform_removed});
  world_.set_region_observer({this, &map_installed, &map_changed, &map_removed});
}

SessionWorldOwner::~SessionWorldOwner() {
  world_.set_view_observer({});
  world_.set_transform_observer({});
  world_.set_region_observer({});
}

void SessionWorldOwner::reset(std::uint32_t generation,
                              std::uint32_t epoch) noexcept {
  replace_epoch(epoch);
  playback_ = {};
  generation_ = generation;
  frame_.reset(generation);
  latches_ = {};
  root_scene_gate_ = {};
}

void SessionWorldOwner::replace_epoch(std::uint32_t epoch) noexcept {
  world_.reset(epoch);
  cameras_.clear();
  transforms_.reset();
  maps_.reset();
  transform_parent_rejected_ = false;
  snapshots_.clear();
  queued_bytes_ = 0;
  consumed_snapshots_ = 0;
  snapshot_time_.reset();
  root_scene_gate_ = session_scene_gate(latches_, session_scene_facts(world_));
  last_snapshot_ = {};
  wire_camera_.reset();
  wire_camera_view_.reset();
}

void SessionWorldOwner::queue_snapshot(std::vector<std::byte> frame) {
  queued_bytes_ += frame.size();
  snapshots_.push_back(std::move(frame));
}

void SessionWorldOwner::observe_transition(
    net::HomeConnectionPhase phase, bool warp_active, double delta_ms) noexcept {
  latches_.warp_active = warp_active;
  frame_.observe(generation_, world_, phase, latches_, delta_ms);
}

void SessionWorldOwner::consume_snapshots() {
  if (snapshots_.empty()) return;
  const auto frame_now = clock_.now();
  while (!snapshots_.empty()) {
    const auto next = advance_snapshot_playback(
        playback_, static_cast<std::uint32_t>(snapshots_.size()), frame_now);
    if (!next) break;
    snapshot_time_ = *next;
    struct DecodeClockScope {
      std::optional<double>& sample;
      ~DecodeClockScope() { sample.reset(); }
    } scope{snapshot_time_};
    auto frame = std::move(snapshots_.front());
    snapshots_.pop_front();
    queued_bytes_ -= frame.size();
    last_snapshot_ = world_.apply_snapshot(frame, snapshot_observer_);
    if (last_snapshot_.complete()) {
      transforms_.begin_snapshot();
      transforms_.consume_snapshot(animation_clock());
    }
    ++consumed_snapshots_;
  }
}

void SessionWorldOwner::begin_world_frame() noexcept {
  transforms_.begin_frame();
}

const world::TransformPose* SessionWorldOwner::resolve_transform(
    world::EntityHandle handle, const world::TransformOwnerView& view) noexcept {
  return transforms_.resolve_world(handle, view, animation_clock());
}

core::ScalarClock SessionWorldOwner::animation_clock() noexcept {
  return {this, [](void* raw) noexcept {
    const auto& owner = *static_cast<SessionWorldOwner*>(raw);
    return owner.snapshot_time_ ? *owner.snapshot_time_ : owner.clock_.now();
  }};
}

void SessionWorldOwner::sample_wire_camera() noexcept {
  wire_camera_.reset();
  wire_camera_view_.reset();
  const auto handle = world_.first_view_handle();
  const auto* view = world_.first_view();
  if (!handle || !view) return;
  const auto found = cameras_.find(*handle);
  if (found == cameras_.end()) return;
  wire_camera_ = {found->second.x(), found->second.y(), view->zoom};
  wire_camera_view_ = handle;
}

void SessionWorldOwner::advance_root_scene() noexcept {
  const auto facts = session_scene_facts(world_);
  advance_session_scene_latches(latches_, facts);
  root_scene_gate_ = session_scene_gate(latches_, facts);
}

void SessionWorldOwner::view_updated(
    void* raw, std::uint32_t handle, net::WorldViewField field,
    const net::WorldViewState& state, net::WorldViewUpdateMode mode) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  const auto entry =
      owner.cameras_.try_emplace(handle, owner.animation_clock()).first;
  entry->second.observer().notify(field, state, mode);
}

void SessionWorldOwner::view_removed(void* raw, std::uint32_t handle) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  owner.cameras_.erase(handle);
  if (owner.wire_camera_view_ == handle) {
    owner.wire_camera_.reset();
    owner.wire_camera_view_.reset();
  }
}

void SessionWorldOwner::transform_installed(
    void* raw, std::uint32_t handle, std::uint32_t parent) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  owner.transforms_.install(world::EntityHandle{handle});
  transform_parent(raw, handle, parent);
}

void SessionWorldOwner::transform_changed(
    void* raw, std::uint32_t handle, net::WorldTransformField field,
    const net::WorldTransformState& state) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  auto* animation = owner.transforms_.animation(world::EntityHandle{handle});
  if (!animation) return;
  switch (field) {
    case net::WorldTransformField::x: animation->pending_x = state.x; break;
    case net::WorldTransformField::y: animation->pending_y = state.y; break;
    case net::WorldTransformField::angle:
      animation->pending_angle = state.angle;
      break;
  }
}

void SessionWorldOwner::transform_parent(
    void* raw, std::uint32_t handle, std::uint32_t parent) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  const auto target = parent ? std::optional{world::EntityHandle{parent}}
                             : std::nullopt;
  if (!owner.transforms_.set_parent(world::EntityHandle{handle}, target))
    owner.transform_parent_rejected_ = true;
}

void SessionWorldOwner::transform_removed(
    void* raw, std::uint32_t handle) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  owner.transforms_.remove(world::EntityHandle{handle});
}

void SessionWorldOwner::map_installed(void* raw, std::uint32_t handle) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  (void)owner.maps_.install({handle});
}

void SessionWorldOwner::map_changed(void* raw, std::uint32_t handle,
                                    std::uint32_t map_handle,
                                    std::uint16_t resource_kind,
                                    std::uint32_t seed) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  (void)map_handle;
  (void)owner.maps_.replace({handle}, {resource_kind, seed});
}

void SessionWorldOwner::map_removed(void* raw, std::uint32_t handle) noexcept {
  auto& owner = *static_cast<SessionWorldOwner*>(raw);
  (void)owner.maps_.remove({handle});
}

}  // namespace florr::client::browser

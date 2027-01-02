#pragma once

#include "app/session.hpp"
#include "world/world_snapshot.hpp"

namespace florr::app {

inline world::WorldRead published_world(const LogicalSession& state) {
  return {state.world, state.publication_snapshot};
}

inline core::Vec2 world_interest_extents(const LogicalSession& state) {
  const auto stats = published_world(state)->player_stats(state.life);
  const auto* player = published_world(state)->players().find_life(state.life);
  // Match the publication AOI, including motion and entity-radius padding.
  return world::player_view_extents(stats.vision_delta, player ? player->camera_zoom : 1.0) +
         core::Vec2{128, 128};
}

inline core::Vec2 world_interest_center(const LogicalSession& state, core::Vec2 player_position) {
  auto center = player_position;
  if (state.camera_glide_steps > 0 && state.world_baseline && !state.spawn_pending) {
    center = {(player_position.x + static_cast<double>(state.entity_x)) * 0.5,
              (player_position.y + static_cast<double>(state.entity_y)) * 0.5};
  }
  const auto world = published_world(state);
  if (!world) return center;
  const auto stats = world->player_stats(state.life);
  const auto* player = world->players().find_life(state.life);
  const double vision = 1.0 + stats.vision_delta;
  const double zoom =
      std::clamp(player ? player->camera_zoom : 1.0, 1.0, std::max(1.0, 1.2 * vision));
  // Native client camera clamps inside [bounds.min + half_view, bounds.max - half_view]
  // using 1920x1080 cover-scaled base half-extents (960 x 540 * vision / zoom).
  // Clamping the AOI center the same way keeps the far side of the viewport populated
  // when the flower approaches a map edge and moves off screen center.
  const double half_w = 960.0 * vision / zoom;
  const double half_h = 540.0 * vision / zoom;
  const auto& bounds = world->map().bounds();
  const auto clamp_axis = [](double value, double lo, double hi, double half) {
    if (hi - lo <= half * 2.0) return (lo + hi) * 0.5;
    return std::clamp(value, lo + half, hi - half);
  };
  return {clamp_axis(center.x, bounds.min_x, bounds.max_x, half_w),
          clamp_axis(center.y, bounds.min_y, bounds.max_y, half_h)};
}

// Event pointers borrow the same immutable publication as PublishViews.
struct PublishEvents {
  using List = std::vector<const world::WorldEvent*>;
  static constexpr std::uint32_t invalid_impact = ~std::uint32_t{0};
  struct Impact {
    std::uint64_t sequence;
    core::EntityId entity;
    world::event::Feedback feedback;
  };
  PublishEvents(world::WorldRead world, std::uint64_t floor);
  [[nodiscard]] std::span<const Impact> feedback_after(std::uint64_t cursor) const;
  [[nodiscard]] std::span<const world::WorldEvent* const> after(
      const List& events, std::uint64_t cursor) const;
  [[nodiscard]] const world::WorldEvent* drop_after(core::EntityId id, std::uint64_t cursor) const;
  std::uint64_t floor;
  std::vector<Impact> impacts;
  // Intrusive per-slot reverse chains (newest sequence first) for O(|visible|) impact queries.
  std::vector<std::uint32_t> impact_head_by_slot;
  std::vector<std::uint32_t> impact_next;
  List effects, drops;
};

// Each worker extends its own cache. Crowded maps share immutable flower
// views and the classification of events since the oldest admitted cursor.
class PublishViews {
 public:
  explicit PublishViews(world::WorldRead world) : world_(world) {}
  explicit PublishViews(const world::WorldInstance& world) : world_(&world) {}

  // The seed cache must outlive all of its workers.
  PublishViews for_worker() const {
    PublishViews worker(world_);
    worker.slots_ = slots_;
    worker.events_ = events_;
    return worker;
  }

  const PublishEvents& events(std::uint64_t cursor) {
    if (!events_ || cursor < events_->floor) {
      events_ = std::make_shared<PublishEvents>(world_, cursor);
    }
    return *events_;
  }

  const world::WorldEntityView* find(core::EntityId id) {
    if (world_.frozen()) return world_.frozen_view(id);
    if (id.slot >= slots_.size()) {
      slots_.resize(id.slot + 1);
    }
    auto& slot = slots_[id.slot];
    if (slot && slot->id == id) {
      return slot;
    }
    auto value = world_.view(id);
    if (!value) {
      return nullptr;
    }
    slot = &entities_.emplace_back(std::move(*value));
    return slot;
  }

 private:
  world::WorldRead world_;
  std::shared_ptr<const PublishEvents> events_;
  std::deque<world::WorldEntityView> entities_;
  std::vector<const world::WorldEntityView*> slots_;
};

inline constexpr std::uint32_t region_handle = 32771;
inline constexpr std::uint32_t view_handle = 32770;
// Field 89 bit 2 is the original client's start-page gate: with this bit set
// and no local player entity the title screen reaches status 0 and draws the
// Ready button. Clearing it enters the world. This is an observed consumer
// state, not a value the host writes into browser memory.
inline constexpr std::uint8_t ready_view_flags = 4;

std::uint16_t wire_angle(const world::WorldEntityView& entity);
Bytes world_clock_record();
void append_admin_channels(LogicalSession& state, std::vector<Bytes>& records, bool force = false);
void append_shop_projection(LogicalSession& state, std::vector<Bytes>& records, bool force = false);
void append_pyramid_map_command(LogicalSession& state, std::vector<Bytes>& commands,
                                bool force = false);
void append_transfer_motion(LogicalSession& state, double seconds, std::vector<Bytes>& records);
std::vector<Bytes> start_page_records(LogicalSession& state);
void recycle_wire_handles(LogicalSession& state, std::span<const std::uint32_t> deleted);
void clear_petal_slots(LogicalSession& state, std::vector<std::uint32_t>& deleted);
std::vector<Bytes> world_baseline_records(LogicalSession& state, PhaseDurations& phases,
                                          bool include_region, PublishViews& views,
                                          std::vector<Bytes>& commands);
inline std::vector<Bytes> world_baseline_records(LogicalSession& state, PhaseDurations& phases,
                                                 bool include_region, PublishViews& views) {
    std::vector<Bytes> unused_commands;
    return world_baseline_records(state, phases, include_region, views, unused_commands);
}
std::vector<Bytes> world_delta_records(LogicalSession& state, PhaseDurations& phases,
                                       PublishViews& views, std::vector<Bytes>& commands);
inline std::vector<Bytes> world_delta_records(LogicalSession& state, PhaseDurations& phases,
                                              PublishViews& views) {
    std::vector<Bytes> unused_commands;
    return world_delta_records(state, phases, views, unused_commands);
}

void clear_entity_cache(LogicalSession& state);
void collect_region_deletions(LogicalSession& state, std::vector<std::uint32_t>& deleted);
std::uint32_t next_player_handle(std::uint32_t handle);

}  // namespace florr::app

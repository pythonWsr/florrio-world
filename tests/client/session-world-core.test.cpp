#include "browser/session_world.hpp"
#include "net/packet_writer.hpp"
#include "net/wire/protocol.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace florr::client;
using Bytes = std::vector<std::byte>;
namespace protocol = florr::wire::protocol;

struct Clock {
  double now{};
  core::ScalarClock source() noexcept {
    return {this, [](void* raw) noexcept {
      return static_cast<Clock*>(raw)->now;
    }};
  }
};

class Writer {
 public:
  Writer& byte(std::uint8_t value) {
    assert(writer_.write_byte(value));
    return *this;
  }
  Writer& varuint(std::uint32_t value) {
    assert(writer_.write_varuint32(value));
    return *this;
  }
  Writer& fixed(std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
      byte(static_cast<std::uint8_t>(value >> shift));
    return *this;
  }
  Writer& handle(std::uint32_t value) { return fixed(std::rotr(value, 15)); }
  Writer& number(float value) { return fixed(std::bit_cast<std::uint32_t>(value)); }
  Writer& append(std::span<const std::byte> value) {
    assert(writer_.write_bytes(value));
    return *this;
  }
  Bytes finish() const {
    return {writer_.bytes().begin(), writer_.bytes().end()};
  }

 private:
  std::array<std::byte, 4096> storage_{};
  net::PacketWriter writer_{storage_};
};

Bytes snapshot(std::span<const Bytes> records, std::uint32_t tick,
               std::span<const std::uint32_t> deleted = {},
               std::uint32_t epoch = 7, std::uint32_t acknowledgment = 0) {
  Writer block;
  block.varuint(static_cast<std::uint32_t>(deleted.size())).byte(0);
  for (const auto handle : deleted) block.handle(handle);
  block.byte(0);
  for (const auto& record : records) block.append(record);
  const auto body = block.handle(0).finish();
  return Writer{}.byte(1).varuint(epoch).varuint(tick).varuint(acknowledgment)
      .varuint(static_cast<std::uint32_t>(body.size())).append(body)
      .byte(0).byte(0).varuint(0).byte(0).byte(0).varuint(0).finish();
}

Bytes scene(std::uint32_t handle) {
  return Writer{}.handle(handle).byte(203).varuint(1)
      .varuint(1 ^ 1).byte(1).varuint(1).finish();
}

Bytes view(std::uint32_t handle, float x, float y,
           std::uint32_t followed = 0) {
  return Writer{}.handle(handle).byte(203).varuint(1)
      .varuint(44 ^ 1).handle(followed).varuint((47 - 44) ^ 1).number(x)
      .varuint((50 - 47) ^ 1).number(y).varuint(1).finish();
}

Bytes full_view(std::uint32_t handle, float x, float y) {
  return Writer{}.handle(handle)
      .byte(protocol::entity_header::xor_mask ^ protocol::entity_header::full)
      .varuint(protocol::entity_component::view ^ 1).varuint(1)
      .handle(0).varuint(0).byte(0).byte(0).number(x).varuint(0).byte(0)
      .number(y).number(1).byte(4).finish();
}

Bytes transform(std::uint32_t handle, float x, float y,
                std::uint32_t parent = 0, bool full = false) {
  Writer record;
  record.handle(handle);
  if (full) {
    record.byte(protocol::entity_header::xor_mask ^ protocol::entity_header::full)
        .varuint(7 ^ 1).varuint((27 - 7) ^ 1).varuint(1)
        .number(x).number(y).handle(0).byte(0).byte(0)
        .handle(parent).handle(0);
  } else {
    record.byte(203).varuint(1)
        .varuint(29 ^ 1).number(x).varuint((30 - 29) ^ 1).number(y)
        .varuint((100 - 30) ^ 1).handle(parent).varuint(1);
  }
  return record.finish();
}

void near(float actual, float expected) {
  assert(std::abs(actual - expected) < 0.0001f);
}

void queued_updates_and_frame_order() {
  Clock clock{100};
  net::HomeWorld world;
  browser::SessionWorldOwner owner(world, clock.source());
  owner.reset(3, 7);
  const auto packet = snapshot(std::array{scene(32769),
      view(32774, 12, -6, 32769)}, 1);
  owner.queue_snapshot(packet);
  assert(!world.first_view() && !owner.has_consumed_snapshot());
  assert(owner.queued_snapshots() == 1 && owner.queued_bytes() == packet.size());
  owner.observe_transition(net::HomeConnectionPhase::open, false, 100);
  assert(!owner.frame_state().first_view_present);
  assert(!owner.frame_state().transition_target);

  struct Effects final : browser::SessionFrameEffects {
    browser::SessionWorldOwner& owner;
    std::string order;
    explicit Effects(browser::SessionWorldOwner& value) : owner(value) {}
    void consume_world() override {
      order += 'C';
      owner.consume_snapshots();
    }
    void flush_transport() override { order += 'F'; }
    void world_frame() override {
      order += 'W';
      owner.sample_wire_camera();
    }
    void root_ui() override {
      order += 'U';
      owner.advance_root_scene();
    }
  } effects(owner);
  browser::dispatch_session_frame(effects);
  assert(effects.order == "CFWFU");
  assert(owner.has_consumed_snapshot() && owner.consumed_snapshots() == 1);
  assert(owner.queued_snapshots() == 0 && owner.queued_bytes() == 0);
  assert(owner.last_snapshot().complete() && world.first_view());
  assert(owner.wire_camera_view() == 32774);
  assert(owner.wire_camera()->x == 0 && owner.wire_camera()->y == 0);
  assert(owner.latches().primary_latch && !owner.latches().fallback_latch);
  assert(!ui::home_scene_gate(owner.root_scene_gate()));
  // Root UI sees the consumed world; transition observation waits one frame.
  assert(!owner.frame_state().first_view_present);
  clock.now += 60;
  owner.observe_transition(net::HomeConnectionPhase::open, false, 60);
  owner.sample_wire_camera();
  assert(owner.frame_state().first_view_handle == 32774);
  assert(owner.frame_state().followed_entity == 32769);
  assert(owner.frame_state().transition_target);
  near(owner.frame_state().scene_progress, 0.06f);
  near(owner.wire_camera()->x, 6);
  near(owner.wire_camera()->y, -3);
}

void playback_clock_and_repeated_updates() {
  Clock clock{100};
  net::HomeWorld world;
  browser::SessionWorldOwner owner(world, clock.source());
  owner.reset(1, 7);
  owner.queue_snapshot(snapshot(std::array{full_view(32774, 10, -4)}, 1));
  owner.consume_snapshots();
  owner.sample_wire_camera();
  assert(owner.last_snapshot().complete());
  assert(owner.wire_camera()->x == 10 && owner.wire_camera()->y == -4);

  clock.now = 150;
  owner.queue_snapshot(snapshot(std::array{view(32774, 34, -16)}, 2));
  owner.consume_snapshots();
  assert(owner.playback().applied_ms == 150);
  clock.now = 160;
  owner.sample_wire_camera();
  near(owner.wire_camera()->x, 12);
  near(owner.wire_camera()->y, -5);

  clock.now = 180;
  owner.queue_snapshot(snapshot(std::array{view(32774, 34, -16)}, 3));
  owner.consume_snapshots();
  assert(owner.queued_snapshots() == 1 && owner.consumed_snapshots() == 2);
  clock.now = 200;
  owner.consume_snapshots();
  assert(owner.playback().applied_ms == 200);
  clock.now = 210;
  owner.sample_wire_camera();
  near(owner.wire_camera()->x, 21.166666f);
  near(owner.wire_camera()->y, -9.583333f);

  // A backlog uses one frame sample and a distinct timestamp per decoded item.
  clock.now = 300;
  owner.queue_snapshot(snapshot(std::array{view(32774, 50, -20)}, 4));
  owner.queue_snapshot(snapshot(std::array{view(32774, 70, -30)}, 5));
  owner.queue_snapshot(snapshot(std::array{view(32774, 90, -40)}, 6));
  owner.consume_snapshots();
  assert(owner.playback().applied_ms == 300);
  assert(owner.queued_snapshots() == 1 && world.maximum_tick() == 5);
  clock.now = 349.94;
  owner.consume_snapshots();
  assert(owner.queued_snapshots() == 1);
  clock.now = 350;
  owner.consume_snapshots();
  assert(owner.queued_snapshots() == 0 && world.maximum_tick() == 6);
  assert(owner.playback().applied_ms == 350);
  owner.sample_wire_camera();
  clock.now = 470;
  owner.sample_wire_camera();
  assert(owner.wire_camera()->x == 90 && owner.wire_camera()->y == -40);
}

void removal_epoch_and_session_lifetimes() {
  Clock clock{100};
  net::HomeWorld world;
  browser::SessionWorldOwner owner(world, clock.source());
  owner.reset(1, 7);
  owner.queue_snapshot(snapshot(std::array{scene(32769),
      view(32774, 12, -6, 32769), view(32775, 24, -12)}, 1));
  owner.consume_snapshots();
  owner.advance_root_scene();
  clock.now = 160;
  owner.observe_transition(net::HomeConnectionPhase::open, false, 60);
  owner.sample_wire_camera();
  assert(owner.camera_owner_count() == 2);
  assert(owner.wire_camera_view() == 32774);
  owner.queue_snapshot(snapshot({}, 2, std::array{32774u, 32769u}));
  owner.consume_snapshots();
  owner.sample_wire_camera();
  assert(owner.last_snapshot().complete() && owner.camera_owner_count() == 1);
  assert(owner.wire_camera_view() == 32775);
  owner.observe_transition(net::HomeConnectionPhase::connecting, false, 0);
  assert(owner.frame_state().generation == 1);
  assert(owner.frame_state().scene_progress > 0);
  assert(world.first_view_handle() == 32775 && owner.playback().active);

  const auto playback_time = owner.playback().applied_ms;
  const auto progress = owner.frame_state().scene_progress;
  const auto primary_latch = owner.latches().primary_latch;
  owner.queue_snapshot(snapshot(std::array{view(32775, 999, 999)}, 3));
  owner.replace_epoch(8);
  assert(owner.queued_snapshots() == 0 && owner.queued_bytes() == 0);
  assert(!owner.has_consumed_snapshot() && !owner.wire_camera());
  assert(owner.camera_owner_count() == 0 && world.entity_count() == 0);
  assert(owner.playback().active && owner.playback().applied_ms == playback_time);
  assert(owner.frame_state().scene_progress == progress);
  assert(owner.latches().primary_latch == primary_latch);

  owner.queue_snapshot(snapshot(std::array{full_view(65542, 80, -40)}, 1, {}, 8));
  owner.consume_snapshots();
  assert(owner.queued_snapshots() == 1);
  clock.now = 220;
  owner.consume_snapshots();
  owner.sample_wire_camera();
  assert(owner.last_snapshot().complete() && owner.wire_camera_view() == 65542);
  assert(owner.wire_camera()->x == 80 && owner.wire_camera()->y == -40);
  owner.reset(2, 9);
  assert(world.epoch() == 9 && world.entity_count() == 0);
  assert(!owner.playback().active && owner.playback().applied_ms == 0);
  assert(owner.frame_state().generation == 2);
  assert(owner.frame_state().scene_progress == 0);
  assert(!owner.latches().primary_latch && !owner.latches().fallback_latch);
}

void failure_consumption_and_observer_detach() {
  Clock clock{100};
  net::HomeWorld world;
  {
    browser::SessionWorldOwner owner(world, clock.source());
    owner.reset(1, 7);
    owner.queue_snapshot({std::byte{1}});
    owner.consume_snapshots();
    assert(owner.has_consumed_snapshot() && owner.queued_snapshots() == 0);
    assert(owner.last_snapshot().status == net::HomeWorldSnapshotStatus::malformed);
    assert(owner.playback().active && owner.playback().applied_ms == 100);
  }
  // Destroying the frame owner removes its synchronous observer.
  const auto packet = snapshot(std::array{
      view(32774, 20, -10), transform(32769, 2, 3)}, 1);
  assert(world.apply_snapshot(packet).complete());
  world.reset();
}

void consumed_header_precedes_entity_effects() {
  Clock clock{100};
  net::HomeWorld world;
  struct Progress {
    net::HomeWorld& world;
    std::vector<std::array<std::uint32_t, 4>> samples;
  } progress{world, {}};
  browser::SessionWorldOwner owner(world, clock.source(),
      {&progress, [](void* raw, std::uint32_t tick, std::uint32_t ack) {
         auto& value = *static_cast<Progress*>(raw);
         value.samples.push_back({tick, ack, value.world.maximum_tick(),
             static_cast<std::uint32_t>(value.world.entity_count())});
       }});
  owner.reset(1, 7);
  owner.queue_snapshot(snapshot(std::array{full_view(32774, 10, 20)},
                                3, {}, 7, 5));
  assert(progress.samples.empty());
  owner.consume_snapshots();
  assert(progress.samples.size() == 1);
  assert((progress.samples.back() ==
          std::array<std::uint32_t, 4>{3, 5, 3, 0}));
  assert(world.entity_count() == 1);

  clock.now = 110;
  owner.queue_snapshot(snapshot({}, 2, {}, 7, 1));
  owner.consume_snapshots();
  assert(progress.samples.size() == 1 && owner.queued_snapshots() == 1);
  clock.now = 150;
  owner.consume_snapshots();
  assert((progress.samples.back() ==
          std::array<std::uint32_t, 4>{2, 1, 3, 1}));
  assert(world.acknowledgment() == 1);

  clock.now = 200;
  owner.queue_snapshot(Writer{}.byte(1).varuint(7).varuint(4).varuint(6)
      .varuint(20).finish());
  owner.consume_snapshots();
  assert(progress.samples.size() == 3);
  assert((progress.samples.back() ==
          std::array<std::uint32_t, 4>{4, 6, 4, 1}));
  assert(owner.last_snapshot().status == net::HomeWorldSnapshotStatus::malformed);

  clock.now = 250;
  owner.queue_snapshot(snapshot({}, 5, {}, 8, 7));
  owner.consume_snapshots();
  assert(progress.samples.size() == 3);
  assert(owner.last_snapshot().status ==
         net::HomeWorldSnapshotStatus::epoch_mismatch);
}

void transform_decode_snapshot_and_render_boundaries() {
  Clock clock{100};
  net::HomeWorld world;
  browser::SessionWorldOwner owner(world, clock.source());
  const world::EntityHandle child{32769};
  const world::EntityHandle parent{32770};
  owner.reset(1, 7);
  owner.queue_snapshot(snapshot(std::array{
      transform(child.value(), 2, 3, parent.value(), true),
      transform(parent.value(), 10, 20)}, 1));
  owner.consume_snapshots();
  assert(owner.last_snapshot().complete());
  assert(owner.transforms().size() == 2);
  assert(owner.first_map() == std::nullopt);
  assert(!owner.transform_parent_rejected());
  assert(owner.transforms().parent(child) == parent);
  const auto& initial = owner.transforms().state(child)->animation;
  assert(initial.x.active && initial.x.previous == 2 && initial.x.target == 2);
  assert(initial.x.timestamp == 100 && !initial.pending_x);
  owner.begin_world_frame();
  const auto* first = owner.resolve_transform(child, {});
  assert(first && first->position.x == 12 && first->position.y == 23);

  clock.now = 150;
  owner.queue_snapshot(snapshot(std::array{
      transform(child.value(), 4, 6, parent.value(), true),
      transform(parent.value(), 30, 40, 0, true)}, 2));
  owner.consume_snapshots();
  const auto& changed = owner.transforms().state(child)->animation;
  assert(changed.x.previous == 2 && changed.x.target == 4);
  assert(changed.y.previous == 3 && changed.y.target == 6);
  assert(changed.x.timestamp == 150 && !changed.pending_x);
  // Snapshot updates do not invalidate a pose already sampled this frame.
  assert(owner.resolve_transform(child, {})->position.x == 12);

  clock.now = 200;
  owner.queue_snapshot(snapshot(std::array{
      transform(child.value(), 4, 6, parent.value(), true)}, 3));
  owner.consume_snapshots();
  assert(changed.x.timestamp == 150 && changed.x.previous == 2);
  clock.now = 210;
  owner.begin_world_frame();
  const auto* interpolated = owner.resolve_transform(child, {});
  assert(interpolated && interpolated->position.x == 23);
  assert(interpolated->position.y == 34.5);

  clock.now = 250;
  const auto partial = Writer{}.handle(child.value()).byte(203).varuint(1)
      .varuint(29 ^ 1).number(5)
      .varuint((103 - 29) ^ 1).byte(0xa5).finish();
  owner.queue_snapshot(snapshot(std::array{partial}, 4));
  owner.consume_snapshots();
  assert(owner.last_snapshot().status == net::HomeWorldSnapshotStatus::unknown_field);
  assert(world.resolve(child.value())->transform->position.x == 5);
  assert(changed.pending_x == 5 && changed.x.target == 4);
  assert(changed.x.timestamp == 150);
  assert(owner.resolve_transform(child, {})->position.x == 23);

  clock.now = 300;
  owner.queue_snapshot(snapshot({}, 5));
  owner.consume_snapshots();
  assert(owner.last_snapshot().complete());
  assert(!changed.pending_x && changed.x.previous == 4 && changed.x.target == 5);
  assert(changed.x.timestamp == 300);
  owner.queue_snapshot(snapshot({}, 6, std::array{parent.value()}));
  clock.now = 350;
  owner.consume_snapshots();
  assert(!owner.transforms().contains(parent));
  assert(!owner.transforms().parent(child));
  assert(world.resolve(child.value())->transform->position.x == 5);
  owner.replace_epoch(8);
  assert(owner.transforms().size() == 0 && !owner.transform_parent_rejected());
}

void transform_reference_arrival_and_explicit_unsupported_cycles() {
  Clock clock{100};
  net::HomeWorld world;
  browser::SessionWorldOwner owner(world, clock.source());
  const world::EntityHandle child{32769};
  const world::EntityHandle parent{32770};
  owner.reset(1, 7);
  owner.queue_snapshot(snapshot(std::array{
      transform(child.value(), 2, 3, parent.value())}, 1));
  owner.consume_snapshots();
  assert(!owner.transforms().parent(child));
  clock.now = 150;
  owner.queue_snapshot(snapshot(std::array{
      transform(parent.value(), 10, 20)}, 2));
  owner.consume_snapshots();
  assert(owner.transforms().parent(child) == parent);
  owner.begin_world_frame();
  assert(owner.resolve_transform(child, {})->position.x == 12);
  clock.now = 200;
  owner.queue_snapshot(snapshot(std::array{
      transform(child.value(), 2, 3, child.value())}, 3));
  owner.consume_snapshots();
  assert(owner.transform_parent_rejected());
  // Reference decoding remains faithful; the bounded pose owner reports its gap.
  assert(world.resolve(child.value())->linked_references->parent_handle ==
         child.value());
  owner.reset(2, 7);
  assert(!owner.transform_parent_rejected() && owner.transforms().size() == 0);
}

}  // namespace

int main() {
  queued_updates_and_frame_order();
  playback_clock_and_repeated_updates();
  removal_epoch_and_session_lifetimes();
  failure_consumption_and_observer_detach();
  consumed_header_precedes_entity_effects();
  transform_decode_snapshot_and_render_boundaries();
  transform_reference_arrival_and_explicit_unsupported_cycles();
}

#include "world/transform_owner.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>

namespace {

using florr::client::core::ScalarClock;
using florr::client::world::EntityHandle;
using florr::client::world::TransformOwner;
using florr::client::world::TransformOwnerView;

struct Clock {
  double now{};
  std::size_t reads{};

  ScalarClock source() noexcept {
    return {this, [](void* context) noexcept {
      auto& clock = *static_cast<Clock*>(context);
      ++clock.reads;
      return clock.now;
    }};
  }
};

void stable_addresses_survive_growth() {
  TransformOwner owner;
  const EntityHandle root{32769};
  assert(owner.install(root));
  auto* root_state = owner.state(root);
  assert(root_state);
  for (std::uint32_t slot = 2; slot < 128; ++slot)
    assert(owner.install(EntityHandle{(1u << 15) | slot}));
  assert(owner.state(root) == root_state);
  assert(owner.size() == 127);
}

void generation_replacement_retains_exact_reference() {
  TransformOwner owner;
  const EntityHandle parent{32769};
  const EntityHandle child{32770};
  const EntityHandle replacement{65537};
  assert(owner.install(parent));
  assert(owner.install(child));
  assert(owner.set_parent(child, parent));
  assert(owner.state(child)->parent == owner.state(parent));
  assert(owner.install(replacement));
  assert(!owner.state(parent));
  assert(owner.state(child)->parent == nullptr);
  assert(owner.parent(child) == parent);
  assert(owner.set_parent(child, parent));
  assert(owner.state(child)->parent == nullptr);
  assert(owner.set_parent(child, replacement));
  assert(owner.state(child)->parent == owner.state(replacement));
}

void reverse_parent_index_releases_outgoing_references() {
  TransformOwner owner;
  const EntityHandle parent{32769}, other{32770}, first{32771}, second{32772},
      third{32773}, next_first{65539};
  for (const auto handle : {first, second, third})
    owner.install(handle);
  for (const auto handle : {first, second, third})
    assert(owner.set_parent(handle, parent));
  assert(owner.set_parent(second, other));
  assert(owner.set_parent(second, std::nullopt));
  assert(owner.set_parent(third, other));
  assert(owner.install(next_first));
  assert(owner.remove(third));
  assert(owner.install(parent));
  assert(owner.install(other));
  assert(owner.state(next_first)->parent == nullptr);
  assert(owner.state(second)->parent == nullptr);
  assert(owner.set_parent(second, parent));
  assert(owner.remove(parent));
  assert(owner.state(second)->parent == nullptr);
  assert(owner.install(parent));
  assert(owner.state(second)->parent == owner.state(parent));
}

void deletion_reuse_and_exact_arrival() {
  TransformOwner owner;
  const EntityHandle parent{32769};
  const EntityHandle child{32770};
  const EntityHandle reused{65537};
  assert(owner.install(parent));
  assert(owner.install(child));
  auto* parent_state = owner.animation(parent);
  parent_state->x.target = 100.0;
  parent_state->y.target = 50.0;
  owner.animation(child)->x.target = 5.0;
  owner.animation(child)->y.target = 6.0;
  assert(owner.set_parent(child, parent));
  Clock clock{.now = 200.0};
  const TransformOwnerView view{};
  const auto* before = owner.resolve_world(child, view, clock.source());
  assert(before && before->position.x == 105.0 && before->position.y == 56.0);
  assert(owner.remove(parent));
  const auto* same_frame = owner.resolve_world(child, view, clock.source());
  assert(same_frame && same_frame->position.x == 105.0 &&
         same_frame->position.y == 56.0);
  assert(owner.install(reused));
  owner.animation(reused)->x.target = 1000.0;
  owner.animation(reused)->y.target = 1000.0;
  owner.begin_frame();
  const auto* after = owner.resolve_world(child, view, clock.source());
  assert(after && after->position.x == 5.0 && after->position.y == 6.0);
  assert(owner.state(child)->parent == nullptr);
  assert(owner.parent(child) == parent);
  assert(owner.install(parent));
  owner.animation(parent)->x.target = -50.0;
  owner.animation(parent)->y.target = -100.0;
  const auto* rebound = owner.resolve_world(child, view, clock.source());
  assert(rebound && rebound->position.x == 5.0 &&
         rebound->position.y == 6.0);
  owner.begin_frame();
  rebound = owner.resolve_world(child, view, clock.source());
  assert(rebound && rebound->position.x == -45.0 &&
         rebound->position.y == -94.0);
  assert(owner.state(child)->parent == owner.state(parent));
}

void snapshot_detach_rebases_only_at_snapshot_boundary() {
  TransformOwner owner;
  const EntityHandle parent{32769}, child{32770};
  owner.install(parent);
  owner.install(child);
  owner.animation(parent)->x.target = 10;
  owner.animation(parent)->y.target = 20;
  owner.animation(child)->x.target = 1;
  owner.animation(child)->x.previous = 1;
  owner.animation(child)->y.target = 2;
  owner.animation(child)->y.previous = 2;
  owner.set_parent(child, parent);
  Clock clock{.now = 1000};
  owner.begin_snapshot();
  auto* pose = owner.resolve_snapshot(child, clock.source());
  assert(pose && pose->after.position.x == 11);
  const auto* rendered = owner.resolve_world(child, {}, clock.source());
  assert(rendered && rendered->position.x == 11);
  owner.set_parent(child, std::nullopt);
  assert(owner.animation(child)->x.target == 1);
  assert(owner.resolve_snapshot(child, clock.source())->cached_parent == parent);
  assert(owner.resolve_world(child, {}, clock.source())->position.x == 11);
  owner.begin_snapshot();
  pose = owner.resolve_snapshot(child, clock.source());
  assert(!pose->cached_parent);
  assert(owner.animation(child)->x.previous == 11);
  assert(owner.animation(child)->x.target == 11);
  assert(owner.animation(child)->y.previous == 22);
  assert(owner.animation(child)->y.target == 22);
  assert(owner.animation(child)->angle.active);
  assert(owner.animation(child)->angle.timestamp == 1000);
  owner.set_parent(child, parent);
  assert(owner.resolve_snapshot(child, clock.source())->after.position.x == 11);
  owner.begin_snapshot();
  assert(owner.resolve_snapshot(child, clock.source())->after.position.x == 21);
  assert(owner.resolve_world(child, {}, clock.source())->position.x == 11);
  owner.begin_frame();
  assert(owner.resolve_world(child, {}, clock.source())->position.x == 21);
}

void snapshot_parent_delete_reuses_cached_generation_pose() {
  TransformOwner owner;
  const EntityHandle parent{32769}, child{32770}, replacement{65537};
  owner.install(parent);
  owner.install(child);
  owner.animation(parent)->x.previous = owner.animation(parent)->x.target = 10;
  owner.animation(child)->x.previous = owner.animation(child)->x.target = 1;
  owner.set_parent(child, parent);
  Clock clock{.now = 1000};
  owner.begin_snapshot();
  owner.consume_snapshot(clock.source());
  assert(owner.snapshot(child)->after.position.x == 11);
  owner.remove(parent);
  owner.install(replacement);
  owner.animation(replacement)->x.target = 100;
  owner.begin_snapshot();
  owner.consume_snapshot(clock.source());
  assert(owner.snapshot(child)->after.position.x == 11);
  assert(owner.animation(child)->x.target == 11);
  assert(!owner.snapshot(child)->cached_parent);
  owner.remove(replacement);
  owner.install(parent);
  owner.animation(parent)->x.target = 10;
  owner.begin_snapshot();
  owner.consume_snapshot(clock.source());
  assert(owner.snapshot(child)->after.position.x == 21);
}

void snapshot_chain_is_iterative() {
  TransformOwner owner;
  constexpr std::uint32_t count = 4096;
  for (std::uint32_t slot = 1; slot <= count; ++slot) {
    const EntityHandle current{(1u << 15) | slot};
    owner.install(current);
    owner.animation(current)->x.target = 1;
    if (slot > 1)
      owner.set_parent(current, EntityHandle{(1u << 15) | (slot - 1)});
  }
  Clock clock{.now = 1000};
  owner.begin_snapshot();
  const auto* snapshot = owner.resolve_snapshot(
      EntityHandle{(1u << 15) | count}, clock.source());
  assert(snapshot && snapshot->after.position.x == count);
}

void snapshot_consumes_dense_swap_removal_order() {
  TransformOwner owner;
  const EntityHandle first{32769}, removed{32770}, last{32771}, added{32772};
  owner.install(first);
  owner.install(removed);
  owner.install(last);
  owner.remove(removed);
  owner.install(added);
  for (const auto handle : {first, last, added})
    owner.animation(handle)->pending_x = 10;
  double next = 1000;
  const ScalarClock clock{&next, [](void* context) noexcept {
    auto& value = *static_cast<double*>(context);
    return value++;
  }};
  owner.begin_snapshot();
  owner.consume_snapshot(clock);
  assert(owner.animation(first)->x.timestamp == 1000);
  assert(owner.animation(last)->x.timestamp == 1002);
  assert(owner.animation(added)->x.timestamp == 1004);
}

void missing_parent_cycles_and_direct_detach() {
  TransformOwner owner;
  const EntityHandle child{32769}, parent{32770}, ancestor{32771};
  assert(owner.install(child));
  assert(owner.set_parent(child, parent));
  assert(owner.parent(child) == parent);
  assert(owner.state(child)->parent == nullptr);
  assert(owner.install(parent));
  assert(owner.set_parent(parent, ancestor));
  assert(owner.install(ancestor));
  assert(!owner.set_parent(ancestor, child));
  assert(!owner.set_parent(child, child));
  assert(!owner.set_parent(child, EntityHandle{}));
  assert(owner.set_parent(child, std::nullopt));
  assert(!owner.parent(child));
  assert(owner.state(child)->parent == nullptr);
}

void deep_hierarchy_does_not_use_recursive_call_stack() {
  TransformOwner owner;
  constexpr std::uint32_t count = 4096;
  for (std::uint32_t slot = 1; slot <= count; ++slot) {
    const EntityHandle handle{(1u << 15) | slot};
    assert(owner.install(handle));
    owner.animation(handle)->x.target = 1.0;
    if (slot > 1)
      assert(owner.set_parent(handle, EntityHandle{(1u << 15) | (slot - 1)}));
  }
  Clock clock{.now = 120.0};
  const auto* pose = owner.resolve_world(
      EntityHandle{(1u << 15) | count}, {}, clock.source());
  assert(pose && pose->position.x == count && pose->position.y == 0.0);
}

void frame_boundary_invalidates_resolved_cache() {
  TransformOwner owner;
  const EntityHandle handle{32769};
  assert(owner.install(handle));
  auto* state = owner.animation(handle);
  state->x.target = 10.0;
  state->y.target = 20.0;
  Clock clock{.now = 120.0};
  const TransformOwnerView view{};
  const auto* first = owner.resolve_world(handle, view, clock.source());
  assert(first && first->position.x == 10.0 && first->position.y == 20.0);
  state->x.target = 30.0;
  state->y.target = 40.0;
  const auto* cached = owner.resolve_world(handle, view, clock.source());
  assert(cached && cached->position.x == 10.0 && cached->position.y == 20.0);
  owner.begin_frame();
  const auto* refreshed = owner.resolve_world(handle, view, clock.source());
  assert(refreshed && refreshed->position.x == 30.0 &&
         refreshed->position.y == 40.0);
}

void selection_offset_is_generation_safe() {
  TransformOwner owner;
  const EntityHandle selected{32769};
  const EntityHandle other{32770};
  assert(owner.install(selected));
  assert(owner.install(other));
  owner.animation(selected)->x.target = 2.0;
  owner.animation(selected)->y.target = 3.0;
  owner.animation(other)->x.target = 4.0;
  owner.animation(other)->y.target = 5.0;
  Clock clock{.now = 120.0};
  const TransformOwnerView view{
      .selected = selected, .selected_offset = {-1.0, 7.0}};
  const auto* selected_pose = owner.resolve_world(selected, view, clock.source());
  const auto* other_pose = owner.resolve_world(other, view, clock.source());
  assert(selected_pose && selected_pose->position.x == 1.0 &&
         selected_pose->position.y == 10.0);
  assert(other_pose && other_pose->position.x == 4.0 &&
         other_pose->position.y == 5.0);
  owner.remove(selected);
  owner.install(EntityHandle{65537});
  owner.begin_frame();
  const auto* stale = owner.resolve_world(other, view, clock.source());
  assert(stale && stale->position.x == 4.0 && stale->position.y == 5.0);
}

}  // namespace

int main() {
  stable_addresses_survive_growth();
  generation_replacement_retains_exact_reference();
  reverse_parent_index_releases_outgoing_references();
  deletion_reuse_and_exact_arrival();
  missing_parent_cycles_and_direct_detach();
  deep_hierarchy_does_not_use_recursive_call_stack();
  frame_boundary_invalidates_resolved_cache();
  selection_offset_is_generation_safe();
  snapshot_detach_rebases_only_at_snapshot_boundary();
  snapshot_parent_delete_reuses_cached_generation_pose();
  snapshot_chain_is_iterative();
  snapshot_consumes_dense_swap_removal_order();
}

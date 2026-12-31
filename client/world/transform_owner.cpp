#include "world/transform_owner.hpp"

#include <cmath>

namespace florr::client::world {
namespace {

TransformPose sample_snapshot_local(const core::TransformAnimation& animation,
                                    core::ScalarClock clock) noexcept {
  const float x = static_cast<float>(core::interpolate_scalar(animation.x, clock));
  const float y = static_cast<float>(core::interpolate_scalar(animation.y, clock));
  return {{x, y}, core::interpolate_angle(animation.angle, clock)};
}

TransformPose compose_snapshot(const TransformPose& local,
                               const TransformPose& parent) noexcept {
  const float angle = static_cast<float>(parent.angle);
  const float sine = std::sin(angle);
  const float cosine = std::cos(angle);
  const float x = static_cast<float>(local.position.x);
  const float y = static_cast<float>(local.position.y);
  const float world_x =
      static_cast<float>(parent.position.x) + (x * cosine - sine * y);
  const float world_y =
      (x * sine + cosine * y) + static_cast<float>(parent.position.y);
  return {{world_x, world_y}, local.angle + parent.angle};
}

void consume_pending(core::ScalarAnimation& scalar,
                     std::optional<double>& pending, bool angle,
                     core::ScalarClock clock) noexcept {
  if (!pending) return;
  const double target = *pending;
  scalar.previous = scalar.active
                        ? (angle ? core::interpolate_angle(scalar, clock)
                                 : core::interpolate_scalar(scalar, clock))
                        : target;
  scalar.timestamp = clock.now();
  scalar.active = true;
  scalar.target = target;
  pending.reset();
}

void rebase_snapshot(core::TransformAnimation& animation,
                     const TransformPose& before,
                     const TransformPose& after,
                     core::ScalarClock clock) noexcept {
  const float before_angle = static_cast<float>(before.angle);
  const float before_sine = std::sin(before_angle);
  const float before_cosine = std::cos(before_angle);
  const float previous_x = static_cast<float>(animation.x.previous);
  const float previous_y = static_cast<float>(animation.y.previous);
  animation.x.previous = static_cast<float>(
      static_cast<float>(before.position.x) +
      (previous_x * before_cosine - before_sine * previous_y));
  const float after_angle = static_cast<float>(after.angle);
  const float after_sine = std::sin(after_angle);
  const float after_cosine = std::cos(after_angle);
  const float target_x = static_cast<float>(animation.x.target);
  const float target_y = static_cast<float>(animation.y.target);
  animation.x.target = static_cast<float>(
      static_cast<float>(after.position.x) +
      (target_x * after_cosine - after_sine * target_y));
  const float rebased_previous_y =
      static_cast<float>(before.position.y) +
      (previous_x * before_sine + before_cosine * previous_y);
  const float rebased_target_y =
      static_cast<float>(after.position.y) +
      (target_x * after_sine + after_cosine * target_y);
  if (!animation.x.active) {
    animation.x.timestamp = clock.now();
    animation.x.active = true;
  }
  animation.y.previous = rebased_previous_y;
  animation.y.target = rebased_target_y;
  if (!animation.y.active) {
    animation.y.timestamp = clock.now();
    animation.y.active = true;
  }
  animation.angle.previous = before.angle + animation.angle.previous;
  animation.angle.target = after.angle + animation.angle.target;
  if (!animation.angle.active) {
    animation.angle.timestamp = clock.now();
    animation.angle.active = true;
  }
}

}  // namespace

bool TransformOwner::install(EntityHandle handle) {
  if (!handle.valid()) return false;
  const auto slot = static_cast<std::size_t>(handle.slot());
  if (slots_.size() <= slot) slots_.resize(slot + 1);
  auto& current = slots_[slot];
  if (current && current->handle == handle) return false;
  auto replacement = std::make_unique<Entry>(handle);
  if (current) {
    const auto old = current->handle;
    unbind_children(old);
    detach_parent(*current);
    erase_dense(*current);
  } else {
    ++size_;
  }
  current = std::move(replacement);
  current->dense_index = dense_.size();
  dense_.push_back(current.get());
  bind_children(*current);
  return true;
}

bool TransformOwner::remove(EntityHandle handle) noexcept {
  auto* current = entry(handle);
  if (!current) return false;
  unbind_children(handle);
  detach_parent(*current);
  erase_dense(*current);
  slots_[handle.slot()].reset();
  --size_;
  return true;
}

void TransformOwner::reset() noexcept {
  slots_.clear();
  parent_references_.clear();
  dense_.clear();
  resolution_path_.clear();
  snapshot_path_.clear();
  size_ = 0;
  epoch_ = 1;
  snapshot_epoch_ = 1;
}

const TransformState* TransformOwner::state(EntityHandle handle) const noexcept {
  const auto* current = entry(handle);
  return current ? &current->transform : nullptr;
}

core::TransformAnimation* TransformOwner::animation(
    EntityHandle handle) noexcept {
  auto* current = entry(handle);
  return current ? &current->transform.animation : nullptr;
}

bool TransformOwner::contains(EntityHandle handle) const noexcept {
  return entry(handle) != nullptr;
}

std::size_t TransformOwner::size() const noexcept {
  return size_;
}

const TransformSnapshotState* TransformOwner::snapshot(
    EntityHandle handle) const noexcept {
  const auto* current = entry(handle);
  return current ? &current->snapshot : nullptr;
}

bool TransformOwner::set_parent(EntityHandle child,
                                std::optional<EntityHandle> parent) {
  auto* child_entry = entry(child);
  if (!child_entry) return false;
  if (!parent) {
    if (!child_entry->parent) return true;
    detach_parent(*child_entry);
    return true;
  }
  if (!parent->valid() || would_cycle(child, *parent)) return false;
  auto* parent_entry = entry(*parent);
  if (child_entry->parent == parent) {
    child_entry->transform.parent =
        parent_entry ? &parent_entry->transform : nullptr;
    return true;
  }
  auto& references = parent_references_[parent->value()];
  references.push_back(child_entry);
  const auto reference_index = references.size() - 1;
  detach_parent(*child_entry);
  child_entry->parent_reference_index = reference_index;
  child_entry->parent = parent;
  child_entry->transform.parent =
      parent_entry ? &parent_entry->transform : nullptr;
  return true;
}

std::optional<EntityHandle> TransformOwner::parent(
    EntityHandle child) const noexcept {
  const auto* current = entry(child);
  return current ? current->parent : std::nullopt;
}

bool TransformOwner::set_independent_angle(EntityHandle handle,
                                           bool independent) noexcept {
  auto* current = entry(handle);
  if (!current) return false;
  if (current->transform.independent_angle == independent) return true;
  current->transform.independent_angle = independent;
  return true;
}

void TransformOwner::invalidate(EntityHandle handle) noexcept {
  if (entry(handle)) invalidate_all();
}

void TransformOwner::invalidate_all() noexcept {
  if (++epoch_ != 0) return;
  for (auto& current : slots_)
    if (current) current->resolved_epoch = 0;
  epoch_ = 1;
}

void TransformOwner::begin_frame() noexcept {
  // A frame has one stable map/selection view and one clock. Resolved poses
  // from the preceding frame must never be reused across that boundary.
  invalidate_all();
}

void TransformOwner::begin_snapshot() noexcept {
  if (++snapshot_epoch_ != 0) return;
  for (auto* current : dense_) current->snapshot_epoch = 0;
  snapshot_epoch_ = 1;
}

const TransformSnapshotState* TransformOwner::resolve_snapshot(
    EntityHandle handle, core::ScalarClock clock) noexcept {
  auto* current = entry(handle);
  if (!current) return nullptr;
  resolve_snapshot_entry(*current, clock);
  return &current->snapshot;
}

void TransformOwner::consume_snapshot(core::ScalarClock clock) noexcept {
  for (auto* current : dense_) resolve_snapshot_entry(*current, clock);
}

const TransformPose* TransformOwner::resolve_world(
    EntityHandle handle, const TransformOwnerView& view,
    core::ScalarClock clock) noexcept {
  auto* current = entry(handle);
  if (!current) return nullptr;
  const auto* selected = selected_state(view);
  const TransformView resolved_view{
      .active_map = view.active_map,
      .selected = selected,
      .selected_offset = view.selected_offset,
  };
  return resolve_entry(*current, resolved_view, clock);
}

TransformOwner::Entry* TransformOwner::entry(EntityHandle handle) noexcept {
  const auto slot = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || slot >= slots_.size() || !slots_[slot] ||
      slots_[slot]->handle != handle) {
    return nullptr;
  }
  return slots_[slot].get();
}

const TransformOwner::Entry* TransformOwner::entry(
    EntityHandle handle) const noexcept {
  const auto slot = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || slot >= slots_.size() || !slots_[slot] ||
      slots_[slot]->handle != handle) {
    return nullptr;
  }
  return slots_[slot].get();
}

const TransformState* TransformOwner::selected_state(
    const TransformOwnerView& view) const noexcept {
  if (!view.selected) return nullptr;
  const auto* selected = entry(*view.selected);
  return selected ? &selected->transform : nullptr;
}

void TransformOwner::unbind_children(EntityHandle handle) noexcept {
  const auto found = parent_references_.find(handle.value());
  if (found == parent_references_.end()) return;
  for (auto* child : found->second) child->transform.parent = nullptr;
}

void TransformOwner::bind_children(Entry& parent) noexcept {
  const auto found = parent_references_.find(parent.handle.value());
  if (found == parent_references_.end()) return;
  for (auto* child : found->second) child->transform.parent = &parent.transform;
}

void TransformOwner::detach_parent(Entry& child) noexcept {
  if (!child.parent) return;
  const auto found = parent_references_.find(child.parent->value());
  auto& references = found->second;
  auto* moved = references.back();
  references[child.parent_reference_index] = moved;
  moved->parent_reference_index = child.parent_reference_index;
  references.pop_back();
  if (references.empty()) parent_references_.erase(found);
  child.parent.reset();
  child.transform.parent = nullptr;
}

void TransformOwner::erase_dense(Entry& current) noexcept {
  auto* moved = dense_.back();
  dense_[current.dense_index] = moved;
  moved->dense_index = current.dense_index;
  dense_.pop_back();
}

void TransformOwner::resolve_snapshot_entry(
    Entry& current, core::ScalarClock clock) noexcept {
  if (current.snapshot_epoch == snapshot_epoch_) return;
  snapshot_path_.clear();
  const auto push = [this](Entry& item) {
    item.snapshot_epoch = snapshot_epoch_;
    snapshot_path_.push_back({&item, 0});
  };
  push(current);
  while (!snapshot_path_.empty()) {
    auto& frame = snapshot_path_.back();
    auto& item = *frame.entry;
    auto& snapshot = item.snapshot;
    auto* parent = item.parent ? entry(*item.parent) : nullptr;
    if (frame.stage == 0) {
      snapshot.before = sample_snapshot_local(item.transform.animation, clock);
      frame.stage = 1;
      if (parent && parent->snapshot_epoch != snapshot_epoch_) {
        push(*parent);
        continue;
      }
    }
    if (frame.stage == 1) {
      if (parent) {
        snapshot.before = compose_snapshot(snapshot.before, parent->snapshot.before);
        snapshot.cached_parent = parent->handle;
        snapshot.cached_parent_pose = parent->snapshot.after;
      } else if (snapshot.cached_parent) {
        frame.stage = 2;
        auto* cached = entry(*snapshot.cached_parent);
        if (cached && cached->snapshot_epoch != snapshot_epoch_) {
          push(*cached);
          continue;
        }
      }
    }
    if (!parent && snapshot.cached_parent) {
      const auto* cached = entry(*snapshot.cached_parent);
      const auto& before = cached ? cached->snapshot.before
                                  : snapshot.cached_parent_pose;
      const auto& after = cached ? cached->snapshot.after
                                 : snapshot.cached_parent_pose;
      rebase_snapshot(item.transform.animation, before, after, clock);
      snapshot.cached_parent.reset();
    }
    auto& animation = item.transform.animation;
    consume_pending(animation.x, animation.pending_x, false, clock);
    consume_pending(animation.y, animation.pending_y, false, clock);
    consume_pending(animation.angle, animation.pending_angle, true, clock);
    snapshot.after = sample_snapshot_local(animation, clock);
    if (parent)
      snapshot.after = compose_snapshot(snapshot.after, parent->snapshot.after);
    snapshot_path_.pop_back();
  }
}

bool TransformOwner::would_cycle(EntityHandle child,
                                 EntityHandle parent) const noexcept {
  std::optional<EntityHandle> cursor = parent;
  while (cursor) {
    if (*cursor == child) return true;
    const auto* current = entry(*cursor);
    if (!current) return false;
    cursor = current->parent;
  }
  return false;
}

const TransformPose* TransformOwner::resolve_entry(
    Entry& current, const TransformView& view, core::ScalarClock clock) noexcept {
  resolution_path_.clear();
  Entry* next = &current;
  TransformPose parent_pose{};
  while (next) {
    if (next->resolved_epoch == epoch_ && next->transform.resolved) {
      parent_pose = next->transform.world;
      break;
    }
    // Preserve the original pre-descent cache marking without C++ recursion.
    next->resolved_epoch = epoch_;
    next->transform.resolved = true;
    resolution_path_.push_back(next);
    auto* parent_entry = next->parent ? entry(*next->parent) : nullptr;
    next->transform.parent =
        parent_entry ? &parent_entry->transform : nullptr;
    next = parent_entry;
  }
  for (auto it = resolution_path_.rbegin(); it != resolution_path_.rend(); ++it) {
    auto& transform = (*it)->transform;
    const auto local = sample_local_position(transform, view, clock);
    transform.world = compose_world_transform(
        local, core::interpolate_angle(transform.animation.angle, clock),
        parent_pose, transform.independent_angle);
    parent_pose = transform.world;
  }
  return &current.transform.world;
}

}  // namespace florr::client::world

#pragma once

#include "world/transform.hpp"
#include "world/world_state.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace florr::client::world {

// The owner keeps transform nodes in individually allocated entries. A slot
// vector may grow or replace a generation without moving an existing node.
struct TransformOwnerView {
  std::optional<TransformMapId> active_map{};
  std::optional<EntityHandle> selected{};
  TransformPoint selected_offset{};
};

struct TransformSnapshotState {
  TransformPose before{};
  TransformPose after{};
  std::optional<EntityHandle> cached_parent{};
  TransformPose cached_parent_pose{};
};

class TransformOwner {
 public:
  TransformOwner() = default;
  TransformOwner(const TransformOwner&) = delete;
  TransformOwner& operator=(const TransformOwner&) = delete;

  // Installs one exact handle. A new generation in the same slot removes the
  // old node without redirecting references to the new generation.
  bool install(EntityHandle handle);
  bool remove(EntityHandle handle) noexcept;
  void reset() noexcept;

  [[nodiscard]] const TransformState* state(EntityHandle handle) const noexcept;
  [[nodiscard]] core::TransformAnimation* animation(
      EntityHandle handle) noexcept;
  [[nodiscard]] bool contains(EntityHandle handle) const noexcept;
  [[nodiscard]] std::size_t size() const noexcept;
  [[nodiscard]] const TransformSnapshotState* snapshot(
      EntityHandle handle) const noexcept;

  // Parent links retain exact generation-bearing references while absent.
  // Self-links, invalid identities and cycles are rejected.
  bool set_parent(EntityHandle child,
                  std::optional<EntityHandle> parent);
  [[nodiscard]] std::optional<EntityHandle> parent(
      EntityHandle child) const noexcept;
  bool set_independent_angle(EntityHandle handle, bool independent) noexcept;

  // Direct animation edits must call invalidate (or wait for the next frame).
  void invalidate(EntityHandle handle) noexcept;
  void invalidate_all() noexcept;
  void begin_frame() noexcept;

  // Snapshot consumption is distinct from the render-frame cache. Structural
  // changes take effect here without discarding an already rendered pose.
  void begin_snapshot() noexcept;
  [[nodiscard]] const TransformSnapshotState* resolve_snapshot(
      EntityHandle handle, core::ScalarClock clock) noexcept;
  void consume_snapshot(core::ScalarClock clock) noexcept;

  // Resolves the typed world pose using the recovered composition arithmetic.
  // The returned pointer remains valid until this handle is removed/replaced.
  [[nodiscard]] const TransformPose* resolve_world(
      EntityHandle handle, const TransformOwnerView& view,
      core::ScalarClock clock) noexcept;

 private:
  struct Entry {
    explicit Entry(EntityHandle identity) noexcept : handle(identity) {
      transform.parent = nullptr;
    }

    EntityHandle handle{};
    TransformState transform{};
    std::optional<EntityHandle> parent{};
    TransformSnapshotState snapshot{};
    std::uint64_t snapshot_epoch{};
    std::uint64_t resolved_epoch{};
    std::size_t dense_index{};
    std::size_t parent_reference_index{};
  };

  struct SnapshotFrame {
    Entry* entry{};
    unsigned stage{};
  };

  [[nodiscard]] Entry* entry(EntityHandle handle) noexcept;
  [[nodiscard]] const Entry* entry(EntityHandle handle) const noexcept;
  [[nodiscard]] const TransformState* selected_state(
      const TransformOwnerView& view) const noexcept;
  void unbind_children(EntityHandle handle) noexcept;
  void bind_children(Entry& parent) noexcept;
  void detach_parent(Entry& child) noexcept;
  void erase_dense(Entry& entry) noexcept;
  void resolve_snapshot_entry(Entry& entry, core::ScalarClock clock) noexcept;
  [[nodiscard]] bool would_cycle(EntityHandle child,
                                 EntityHandle parent) const noexcept;
  [[nodiscard]] const TransformPose* resolve_entry(
      Entry& current, const TransformView& view,
      core::ScalarClock clock) noexcept;

  std::vector<std::unique_ptr<Entry>> slots_{};
  std::unordered_map<std::uint32_t, std::vector<Entry*>> parent_references_{};
  std::vector<Entry*> dense_{};
  std::vector<Entry*> resolution_path_{};
  std::vector<SnapshotFrame> snapshot_path_{};
  std::uint64_t epoch_{1};
  std::uint64_t snapshot_epoch_{1};
  std::size_t size_{};
};

}  // namespace florr::client::world

#pragma once

#include "net/world_transform_decode.hpp"
#include "net/world_view_decode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace florr::client::net {

struct HomeWorldRadius {
  std::uint8_t flags{};
  float value{};
};

struct HomeWorldTransform {
  WorldTransformState position;
  std::uint32_t parent_handle{};
};

struct HomeWorldRegion {
  std::uint16_t resource_kind{65535};
  std::uint32_t seed{};
};

struct HomeWorldShopOffer {
  TypeRarity descriptor;
  std::uint8_t discount{};
};

struct HomeWorldShop {
  std::array<HomeWorldShopOffer, 10> offers{};
  double next_rotation{};
};

struct HomeWorldTime {
  double unix_seconds{};
  double monotonic_milliseconds{};
};

struct HomeWorldEntity {
  std::uint32_t handle{};
  bool arriving{};
  std::optional<HomeWorldRadius> radius;
  std::optional<HomeWorldTransform> transform;
  std::optional<HomeWorldRegion> region;
  std::optional<WorldViewState> view;
  bool has_shop{};
  bool has_time{};
  std::optional<std::size_t> view_pool_index;
};

enum class HomeWorldSnapshotStatus {
  complete,
  malformed,
  unexpected_message,
  epoch_mismatch,
  unknown_header,
  unknown_component,
  unsupported_full_component,
  unsupported_component_owner,
  unknown_field,
  unsupported_command,
  reference_limit,
  invalid_reference_index,
};

struct HomeWorldSnapshotResult {
  HomeWorldSnapshotStatus status{HomeWorldSnapshotStatus::complete};
  std::uint32_t entity{};
  std::uint32_t component{};
  std::uint32_t field{};
  std::uint32_t command_tick{};
  std::uint32_t cursor{};
  std::uint32_t bit_cursor{};
  std::uint32_t tick{};
  std::uint32_t acknowledgment{};
  bool applied_entity_block{};

  [[nodiscard]] bool complete() const noexcept {
    return status == HomeWorldSnapshotStatus::complete;
  }
};

// Owns the homepage's decoded snapshot state. Physical socket reconnects do not
// reset this owner; callers reset only when replacing the logical session.
class HomeWorld {
 public:
  void reset(std::uint32_t epoch = 0) noexcept;

  // Takes the complete logical snapshot, including opcode and epoch. Unsupported
  // payloads remain unread; preceding entity/component mutations are retained.
  [[nodiscard]] HomeWorldSnapshotResult apply_snapshot(
      std::span<const std::byte> frame);

  [[nodiscard]] const WorldViewState* first_view() const noexcept;
  [[nodiscard]] std::optional<std::uint32_t> first_view_handle() const noexcept;
  [[nodiscard]] const HomeWorldEntity* resolve(
      std::uint32_t handle) const noexcept;
  [[nodiscard]] std::span<const std::uint32_t> view_handles() const noexcept {
    return view_handles_;
  }
  [[nodiscard]] const HomeWorldShop* shop() const noexcept {
    return shop_owner_ ? &shop_ : nullptr;
  }
  [[nodiscard]] const HomeWorldTime* time() const noexcept {
    return time_owner_ ? &time_ : nullptr;
  }
  [[nodiscard]] std::size_t entity_count() const noexcept {
    return entities_.size();
  }
  [[nodiscard]] std::uint32_t epoch() const noexcept { return epoch_; }
  [[nodiscard]] std::uint32_t tick() const noexcept { return tick_; }
  [[nodiscard]] std::uint32_t maximum_tick() const noexcept {
    return maximum_tick_;
  }
  [[nodiscard]] std::uint32_t acknowledgment() const noexcept {
    return acknowledgment_;
  }

 private:
  [[nodiscard]] HomeWorldSnapshotResult read_entity_block(PacketReader& reader);
  [[nodiscard]] HomeWorldSnapshotResult read_record(
      PacketReader& reader, HomeWorldEntity& entity, std::uint8_t header);
  [[nodiscard]] HomeWorldSnapshotStatus ensure_component(
      HomeWorldEntity& entity, std::uint32_t component);
  [[nodiscard]] HomeWorldSnapshotResult read_full(
      PacketReader& reader, HomeWorldEntity& entity);
  [[nodiscard]] HomeWorldSnapshotResult read_sparse(
      PacketReader& reader, HomeWorldEntity& entity);
  void erase(std::uint32_t handle) noexcept;

  std::unordered_map<std::uint16_t, HomeWorldEntity> entities_;
  std::vector<std::uint32_t> view_handles_;
  HomeWorldShop shop_;
  HomeWorldTime time_;
  std::optional<std::uint32_t> shop_owner_;
  std::optional<std::uint32_t> time_owner_;
  std::uint32_t epoch_{};
  std::uint32_t tick_{};
  std::uint32_t maximum_tick_{};
  std::uint32_t acknowledgment_{};
};

}  // namespace florr::client::net

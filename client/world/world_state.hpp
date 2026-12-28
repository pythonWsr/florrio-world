#pragma once

#include "core/scalar_animation.hpp"
#include "net/player_byte_decode.hpp"
#include "net/recharge_decode.hpp"
#include "net/world_appearance_decode.hpp"
#include "net/world_transform_decode.hpp"
#include "net/world_vitals_decode.hpp"
#include "world/transform.hpp"
#include "world/web_animation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace florr::client::world {

// Entity handles carry a slot in the low 15 bits and a generation above it.
// This is the semantic identity used by the world store; wire rotation and
// linear-memory object layouts stay at the host boundary.
class EntityHandle {
 public:
  static constexpr std::uint32_t minimum_value = 1u << 15;
  static constexpr std::uint32_t slot_mask = minimum_value - 1;

  constexpr EntityHandle() noexcept = default;
  explicit constexpr EntityHandle(std::uint32_t value) noexcept : value_(value) {}

  [[nodiscard]] constexpr std::uint32_t value() const noexcept { return value_; }
  [[nodiscard]] constexpr bool valid() const noexcept {
    return value_ >= minimum_value;
  }
  [[nodiscard]] constexpr std::uint32_t slot() const noexcept {
    return value_ & slot_mask;
  }
  [[nodiscard]] constexpr std::uint32_t generation() const noexcept {
    return value_ >> 15;
  }

  constexpr bool operator==(const EntityHandle&) const noexcept = default;
  constexpr auto operator<=>(const EntityHandle&) const noexcept = default;

 private:
  std::uint32_t value_{};
};

enum class WorldMutation : std::uint8_t {
  ignored,
  installed,
  updated,
  removed,
  rejected,
};

struct EntityState {
  EntityHandle handle{};
  struct PlayerByteComponent {
    EntityHandle owner{};
    net::PlayerByteState state{};
  };
  struct WorldVitalsComponent {
    net::WorldVitalsState state{};
  };
  struct RechargeComponent {
    net::RechargeState state{};
  };
  struct TransformComponent {
    net::WorldTransformState state{};
    TransformState transform{};
  };
  struct RadiusComponent {
    net::WorldRadiusState state{};
    core::FloatScalarAnimation animation{};
    std::optional<float> pending{};
    std::uint32_t update_serial{};
  };
  struct StyleComponent {
    net::WorldStyleState state{};
    // The style object starts visible; later render consumers can update this
    // typed bit without exposing the original object layout.
    bool visible{true};
  };
  struct WebComponent {
    WebAnimationState animation{};
    std::uint8_t value{};
    std::uint32_t attached_tick{};
    std::size_t pool_index{};
  };
  std::optional<PlayerByteComponent> player{};
  std::optional<WorldVitalsComponent> vitals{};
  std::optional<RechargeComponent> recharge{};
  std::optional<TransformComponent> transform{};
  std::optional<RadiusComponent> radius{};
  std::optional<StyleComponent> style{};
  std::optional<WebComponent> web{};

  [[nodiscard]] bool has_player() const noexcept { return player.has_value(); }
};

struct PlayerByteUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct WorldVitalsUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct RechargeUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct TransformUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct RadiusUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct StyleUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
};

struct WorldSparseUpdate {
  WorldMutation mutation{WorldMutation::ignored};
  std::uint32_t unknown_field{};
  bool packet_failed{};
  std::uint32_t cursor{};
  std::uint32_t bit_cursor{};
};

void queue_transform_update(
    TransformState& transform, net::WorldTransformField field,
    const net::WorldTransformState& state) noexcept;
[[nodiscard]] net::WorldTransformObserver observe_transform_changes(
    TransformState& transform) noexcept;
void queue_radius_update(EntityState::RadiusComponent& radius,
                         const net::WorldRadiusState& state) noexcept;
[[nodiscard]] net::WorldRadiusObserver observe_radius_changes(
    EntityState::RadiusComponent& radius) noexcept;

class WorldState {
 public:
  static constexpr std::size_t group_capacity = 4;

  void reset() noexcept;

  // Installs a fresh entity identity. Reinstalling a slot with a new
  // generation replaces the old state and clears all references to it.
  WorldMutation install(EntityHandle handle) noexcept;
  WorldMutation install_player(
      EntityHandle handle, net::PlayerByteState state = {},
      std::optional<EntityHandle> owner = std::nullopt) noexcept;
  WorldMutation install_web(EntityHandle handle,
                            std::uint8_t value) noexcept;
  WorldMutation set_web_value(EntityHandle handle,
                              std::uint8_t value) noexcept;
  WorldMutation remove_web(EntityHandle handle) noexcept;
  void begin_web_update() noexcept;
  bool set_player_owner(EntityHandle handle,
                        std::optional<EntityHandle> owner) noexcept;
  WorldMutation remove(EntityHandle handle) noexcept;

  [[nodiscard]] EntityState* resolve(EntityHandle handle) noexcept;
  [[nodiscard]] const EntityState* resolve(EntityHandle handle) const noexcept;
  [[nodiscard]] EntityState::WebComponent* web(EntityHandle handle) noexcept;
  [[nodiscard]] const EntityState::WebComponent* web(
      EntityHandle handle) const noexcept;
  // Rendering follows the client's slot-based draw lookup. Packet mutations
  // continue to use web(), which enforces the full generation identity.
  [[nodiscard]] EntityState::WebComponent* web_for_draw(
      EntityHandle handle) noexcept;
  [[nodiscard]] bool has_web(EntityHandle handle) const noexcept {
    return web(handle) != nullptr;
  }
  [[nodiscard]] std::uint8_t web_value(EntityHandle handle) const noexcept;
  [[nodiscard]] std::size_t web_count() const noexcept {
    return web_components_.size();
  }
  [[nodiscard]] std::optional<EntityHandle> web_handle(
      std::size_t index) const noexcept;
  [[nodiscard]] bool contains(EntityHandle handle) const noexcept {
    return resolve(handle) != nullptr;
  }
  [[nodiscard]] std::size_t entity_count() const noexcept;

  // Reads one delta stream shared by the recovered entity components.
  // Unknown fields stop before their payload, so callers can resume decoding.
  WorldSparseUpdate apply_sparse(EntityHandle handle,
                                 net::PacketReader& reader) noexcept;
  WorldSparseUpdate apply_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;
  PlayerByteUpdate apply_player_prefix(EntityHandle handle,
                                       net::PacketReader& reader) noexcept;
  PlayerByteUpdate apply_player_sparse(EntityHandle handle,
                                       net::PacketReader& reader) noexcept;
  PlayerByteUpdate apply_player_prefix(EntityHandle handle,
                                       std::span<const std::byte> packet) noexcept;
  PlayerByteUpdate apply_player_sparse(EntityHandle handle,
                                       std::span<const std::byte> packet) noexcept;
  WorldVitalsUpdate apply_vitals_sparse(
      EntityHandle handle, net::PacketReader& reader) noexcept;
  WorldVitalsUpdate apply_vitals_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;
  RechargeUpdate apply_recharge_sparse(
      EntityHandle handle, net::PacketReader& reader) noexcept;
  RechargeUpdate apply_recharge_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;
  TransformUpdate apply_transform_sparse(
      EntityHandle handle, net::PacketReader& reader) noexcept;
  TransformUpdate apply_transform_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;
  RadiusUpdate apply_radius_sparse(EntityHandle handle,
                                   net::PacketReader& reader) noexcept;
  RadiusUpdate apply_radius_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;
  StyleUpdate apply_style_sparse(EntityHandle handle,
                                 net::PacketReader& reader) noexcept;
  StyleUpdate apply_style_sparse(
      EntityHandle handle, std::span<const std::byte> packet) noexcept;

  bool set_primary(std::optional<EntityHandle> handle) noexcept;
  bool set_selection(std::optional<EntityHandle> primary,
                     std::span<const EntityHandle> handles) noexcept;
  bool set_collection(std::span<const EntityHandle> handles) noexcept;
  bool set_group(std::size_t index, std::optional<EntityHandle> handle,
                 bool active) noexcept;
  bool set_current_map(std::optional<EntityHandle> handle,
                       bool ready) noexcept;
  [[nodiscard]] std::optional<EntityHandle> current_map() const noexcept {
    return current_map_;
  }
  [[nodiscard]] bool current_map_ready() const noexcept;

  [[nodiscard]] std::optional<EntityHandle> primary() const noexcept {
    return primary_;
  }
  [[nodiscard]] std::span<const EntityHandle> selection() const noexcept {
    return selection_;
  }
  [[nodiscard]] std::span<const EntityHandle> collection() const noexcept {
    return collection_;
  }
  [[nodiscard]] std::optional<EntityHandle> group(
      std::size_t index) const noexcept;
  [[nodiscard]] bool group_active(std::size_t index) const noexcept;
  [[nodiscard]] bool selected(EntityHandle handle) const noexcept;
  [[nodiscard]] std::vector<EntityHandle> frame_entities() const;

 private:
  template <typename Decode>
  PlayerByteUpdate apply_player(EntityHandle handle,
                                net::PacketReader& reader,
                                Decode decode) noexcept;
  void clear_references(EntityHandle handle) noexcept;
  [[nodiscard]] bool retained(EntityHandle handle) const noexcept;
  void detach_web(EntityState& entity) noexcept;
  [[nodiscard]] std::uint32_t next_web_tick() noexcept;

  std::vector<std::optional<EntityState>> entities_;
  std::vector<EntityHandle> web_components_;
  std::uint32_t web_tick_{};
  std::optional<EntityHandle> primary_;
  std::vector<EntityHandle> selection_;
  std::vector<EntityHandle> collection_;
  std::array<std::optional<EntityHandle>, group_capacity> groups_{};
  std::array<bool, group_capacity> group_active_{};
  std::optional<EntityHandle> current_map_;
  bool map_ready_{};
};

}  // namespace florr::client::world

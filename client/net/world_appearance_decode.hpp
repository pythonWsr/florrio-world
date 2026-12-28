#pragma once

#include "net/packet_reader.hpp"

#include <cstdint>

namespace florr::client::net {

struct WorldRadiusState {
  std::uint8_t flags{};
  float radius{};

  bool operator==(const WorldRadiusState&) const = default;
};

enum class WorldRadiusField { flags, radius };

struct WorldRadiusObserver {
  void* context{};
  void (*on_update)(void*, WorldRadiusField,
                    const WorldRadiusState&) noexcept{};

  void notify(WorldRadiusField field,
              const WorldRadiusState& state) const noexcept {
    if (on_update) on_update(context, field, state);
  }
};

// Radius updates intentionally notify even when the value repeats: the
// original client restarts the radius animation for every wire update.
[[nodiscard]] bool decode_appearance_field(
    PacketReader& reader, WorldRadiusState& state, std::uint32_t field,
    WorldRadiusObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the first unknown field.
[[nodiscard]] std::uint32_t decode_radius_sparse(
    PacketReader& reader, WorldRadiusState& state,
    WorldRadiusObserver observer = {}) noexcept;
void reset_world_radius(WorldRadiusState& state) noexcept;

struct WorldStyleState {
  std::uint8_t layer{};
  std::uint8_t flags{};

  bool operator==(const WorldStyleState&) const = default;
};

enum class WorldStyleField { layer, flags };

struct WorldStyleObserver {
  void* context{};
  void (*on_update)(void*, WorldStyleField,
                    const WorldStyleState&) noexcept{};

  void notify(WorldStyleField field,
              const WorldStyleState& state) const noexcept {
    if (on_update) on_update(context, field, state);
  }
};

[[nodiscard]] bool decode_appearance_field(
    PacketReader& reader, WorldStyleState& state, std::uint32_t field,
    WorldStyleObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the first unknown field.
[[nodiscard]] std::uint32_t decode_style_sparse(
    PacketReader& reader, WorldStyleState& state,
    WorldStyleObserver observer = {}) noexcept;
void reset_world_style(WorldStyleState& state) noexcept;

}  // namespace florr::client::net

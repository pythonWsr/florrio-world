#pragma once

#include "net/packet_reader.hpp"

#include <cstdint>

namespace florr::client::net {

struct WorldVitalsState {
  std::uint8_t health{};
  std::uint8_t shield{};
  std::uint8_t health_flags{};
  std::uint8_t mana{};

  bool operator==(const WorldVitalsState&) const = default;
};

enum class WorldVitalsField { health, shield, health_flags, mana };

struct WorldVitalsObserver {
  void* context{};
  void (*on_update)(void*, WorldVitalsField,
                    const WorldVitalsState&) noexcept{};

  void notify(WorldVitalsField field,
              const WorldVitalsState& state) const noexcept {
    if (on_update) on_update(context, field, state);
  }
};

// Returns whether the field is recognized; unknown payloads remain unread.
[[nodiscard]] bool decode_world_vitals_field(
    PacketReader& reader, WorldVitalsState& state, std::uint32_t field,
    WorldVitalsObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the first unknown field.
[[nodiscard]] std::uint32_t decode_world_vitals_sparse(
    PacketReader& reader, WorldVitalsState& state,
    WorldVitalsObserver observer = {}) noexcept;
void reset_world_vitals(WorldVitalsState& state) noexcept;

}  // namespace florr::client::net

#pragma once

#include "net/packet_reader.hpp"

#include <cstdint>

namespace florr::client::net {

struct WorldTransformState {
  float x{};
  float y{};
  double angle{};

  bool operator==(const WorldTransformState&) const = default;
};

enum class WorldTransformField { x, y, angle };

struct WorldTransformObserver {
  void* context{};
  void (*on_change)(void*, WorldTransformField,
                    const WorldTransformState&) noexcept{};

  void notify(WorldTransformField field,
              const WorldTransformState& state) const noexcept {
    if (on_change) on_change(context, field, state);
  }
};

[[nodiscard]] bool decode_transform_field(
    PacketReader& reader, WorldTransformState& state, std::uint32_t field,
    WorldTransformObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the first unknown field.
[[nodiscard]] std::uint32_t decode_transform_sparse(
    PacketReader& reader, WorldTransformState& state,
    WorldTransformObserver observer = {}) noexcept;
void reset_world_transform(WorldTransformState& state) noexcept;

}  // namespace florr::client::net

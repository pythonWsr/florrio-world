#include "net/world_vitals_decode.hpp"

namespace florr::client::net {

bool decode_world_vitals_field(
    PacketReader& reader, WorldVitalsState& state, std::uint32_t field,
    WorldVitalsObserver observer) noexcept {
  switch (field) {
    case 1:
      state.health = reader.read_byte();
      observer.notify(WorldVitalsField::health, state);
      return true;
    case 2:
      state.shield = reader.read_byte();
      observer.notify(WorldVitalsField::shield, state);
      return true;
    case 3:
      state.health_flags = reader.read_byte();
      observer.notify(WorldVitalsField::health_flags, state);
      return true;
    case 11:
      state.mana = reader.read_byte();
      observer.notify(WorldVitalsField::mana, state);
      return true;
    default:
      return false;
  }
}

std::uint32_t decode_world_vitals_sparse(
    PacketReader& reader, WorldVitalsState& state,
    WorldVitalsObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_world_vitals_field(reader, state, field, observer)) return field;
  }
}

void reset_world_vitals(WorldVitalsState& state) noexcept {
  state = {};
}

}  // namespace florr::client::net

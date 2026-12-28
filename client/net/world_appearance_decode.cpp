#include "net/world_appearance_decode.hpp"

namespace florr::client::net {

bool decode_appearance_field(PacketReader& reader, WorldRadiusState& state,
                             std::uint32_t field,
                             WorldRadiusObserver observer) noexcept {
  switch (field) {
    case 19:
      state.flags = reader.read_byte();
      observer.notify(WorldRadiusField::flags, state);
      return true;
    case 20:
      state.radius = reader.read_finite_float32();
      observer.notify(WorldRadiusField::radius, state);
      return true;
    default:
      return false;
  }
}

std::uint32_t decode_radius_sparse(PacketReader& reader,
                                   WorldRadiusState& state,
                                   WorldRadiusObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_appearance_field(reader, state, field, observer)) return field;
  }
}

void reset_world_radius(WorldRadiusState& state) noexcept { state = {}; }

bool decode_appearance_field(PacketReader& reader, WorldStyleState& state,
                             std::uint32_t field,
                             WorldStyleObserver observer) noexcept {
  switch (field) {
    case 27:
      state.layer = reader.read_byte();
      observer.notify(WorldStyleField::layer, state);
      return true;
    case 28:
      state.flags = reader.read_byte();
      observer.notify(WorldStyleField::flags, state);
      return true;
    default:
      return false;
  }
}

std::uint32_t decode_style_sparse(PacketReader& reader, WorldStyleState& state,
                                  WorldStyleObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_appearance_field(reader, state, field, observer)) return field;
  }
}

void reset_world_style(WorldStyleState& state) noexcept { state = {}; }

}  // namespace florr::client::net

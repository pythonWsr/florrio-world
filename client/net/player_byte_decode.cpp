#include "net/player_byte_decode.hpp"

#include <cstdint>

namespace florr::client::net {

void decode_player_byte_prefix(PacketReader& reader, PlayerByteState& state,
                               PlayerByteObserver observer) noexcept {
  state.type = static_cast<std::uint16_t>(reader.read_varuint32());
  observer.notify(PlayerByteField::type, state);
  state.rarity = static_cast<std::uint8_t>(reader.read_varuint32());
  observer.notify(PlayerByteField::rarity, state);
  state.gaze = reader.read_byte();
  observer.notify(PlayerByteField::gaze, state);
  state.byte = reader.read_byte();
  observer.notify(PlayerByteField::byte, state);
  state.flags = reader.read_varuint32();
  observer.notify(PlayerByteField::flags, state);
}

bool decode_player_byte_field(PacketReader& reader, PlayerByteState& state,
                              std::uint32_t field,
                              PlayerByteObserver observer) noexcept {
  switch (field) {
    case 6:
      state.gaze = reader.read_byte();
      observer.notify(PlayerByteField::gaze, state);
      return true;
    case 7:
      state.byte = reader.read_byte();
      observer.notify(PlayerByteField::byte, state);
      return true;
    case 8:
      state.flags = reader.read_varuint32();
      observer.notify(PlayerByteField::flags, state);
      return true;
    default:
      return false;
  }
}

std::uint32_t decode_player_byte_sparse(PacketReader& reader, PlayerByteState& state,
                                       PlayerByteObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_player_byte_field(reader, state, field, observer)) return field;
  }
}

void reset_player_byte_fields(PlayerByteState& state) noexcept {
  state = {.type = 1};
}

}  // namespace florr::client::net

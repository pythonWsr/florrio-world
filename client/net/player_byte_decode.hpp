#pragma once

#include "net/packet_reader.hpp"

#include <cstdint>

namespace florr::client::net {

struct PlayerByteState {
  std::uint16_t type{1};
  std::uint8_t rarity{};
  std::uint8_t gaze{};
  std::uint8_t byte{};
  std::uint32_t flags{};

  bool operator==(const PlayerByteState&) const = default;
};

enum class PlayerByteField { type, rarity, gaze, byte, flags };

// Incremental notification lets a boundary publish each field before reading
// the next one, including when packet storage aliases the destination.
struct PlayerByteObserver {
  void* context{};
  void (*on_update)(void*, PlayerByteField, const PlayerByteState&) noexcept{};

  void notify(PlayerByteField field, const PlayerByteState& state) const noexcept {
    if (on_update) on_update(context, field, state);
  }
};

void decode_player_byte_prefix(PacketReader& reader, PlayerByteState& state,
                               PlayerByteObserver observer = {}) noexcept;
// Returns whether the field is recognized; unknown payloads remain unread.
[[nodiscard]] bool decode_player_byte_field(
    PacketReader& reader, PlayerByteState& state, std::uint32_t field,
    PlayerByteObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the result is the unknown field.
std::uint32_t decode_player_byte_sparse(
    PacketReader& reader, PlayerByteState& state,
    PlayerByteObserver observer = {}) noexcept;
void reset_player_byte_fields(PlayerByteState& state) noexcept;

}  // namespace florr::client::net

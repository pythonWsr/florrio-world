#pragma once

#include "net/packet_reader.hpp"

#include <array>
#include <cstdint>

namespace florr::client::net {

struct RechargeState {
  std::uint32_t slot_counter{};
  std::uint8_t slot_health{};
  std::uint8_t slot_index{};
  // The wire uses a varuint for recharge, but the native component stores
  // only its low 16 bits.
  std::uint16_t slot_recharge{};
  // The native reader preserves only the lock/disabled bits.
  std::uint8_t slot_flags{};
  // Sparse links are one-based indexed typed entity handles. Zero is an
  // explicit empty link and omitted indices retain their prior values.
  std::array<std::uint32_t, 8> slot_petals{};

  bool operator==(const RechargeState&) const = default;
};

enum class RechargeField { counter, health, index, recharge, flags, petals };

struct RechargeObserver {
  void* context{};
  void (*on_update)(void*, RechargeField, const RechargeState&) noexcept{};

  void notify(RechargeField field, const RechargeState& state) const noexcept {
    if (on_update) on_update(context, field, state);
  }
};

[[nodiscard]] bool decode_recharge_field(
    PacketReader& reader, RechargeState& state, std::uint32_t field,
    RechargeObserver observer = {}) noexcept;
// Zero means the sparse terminator; otherwise the first unknown field.
[[nodiscard]] std::uint32_t decode_recharge_sparse(
    PacketReader& reader, RechargeState& state,
    RechargeObserver observer = {}) noexcept;
void reset_recharge(RechargeState& state) noexcept;

}  // namespace florr::client::net

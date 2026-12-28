#include "net/recharge_decode.hpp"

namespace florr::client::net {

bool decode_recharge_field(PacketReader& reader, RechargeState& state,
                           std::uint32_t field,
                           RechargeObserver observer) noexcept {
  switch (field) {
    case 21:
      state.slot_counter = reader.read_varuint32();
      observer.notify(RechargeField::counter, state);
      return true;
    case 23:
      state.slot_health = reader.read_byte();
      observer.notify(RechargeField::health, state);
      return true;
    case 24:
      state.slot_index = reader.read_byte();
      observer.notify(RechargeField::index, state);
      return true;
    case 22:
      state.slot_recharge =
          static_cast<std::uint16_t>(reader.read_varuint32());
      observer.notify(RechargeField::recharge, state);
      return true;
    case 25:
      state.slot_flags = static_cast<std::uint8_t>(reader.read_byte() & 3u);
      observer.notify(RechargeField::flags, state);
      return true;
    case 26: {
      std::uint32_t index = 0;
      for (;;) {
        const auto delta = reader.read_sparse_delta();
        if (!delta) {
          observer.notify(RechargeField::petals, state);
          return true;
        }
        // Keep the nested stream bounded and leave an invalid value's
        // payload unread so the outer sparse consumer can report the exact
        // field boundary.
        if (delta > 8u || index > 8u - delta) return false;
        index += delta;
        state.slot_petals[index - 1] = reader.read_entity_handle();
        observer.notify(RechargeField::petals, state);
      }
    }
    default:
      return false;
  }
}

std::uint32_t decode_recharge_sparse(PacketReader& reader, RechargeState& state,
                                    RechargeObserver observer) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return 0;
    field += delta;
    if (!decode_recharge_field(reader, state, field, observer)) return field;
  }
}

void reset_recharge(RechargeState& state) noexcept {
  state = {};
}

}  // namespace florr::client::net

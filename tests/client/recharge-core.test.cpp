#include "net/packet_reader.hpp"
#include "net/recharge_decode.hpp"
#include "world/world_state.hpp"

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace {

namespace net = florr::client::net;
using Bytes = std::vector<std::byte>;
using florr::client::world::EntityHandle;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;

void variable(Bytes& bytes, std::uint32_t value) {
  do {
    const auto part = value & 127u;
    value >>= 7;
    bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
  } while (value);
}

Bytes sparse(net::RechargeState state) {
  Bytes bytes;
  variable(bytes, 21u ^ 1u);
  variable(bytes, state.slot_counter);
  variable(bytes, (23u - 21u) ^ 1u);
  bytes.push_back(static_cast<std::byte>(state.slot_health));
  variable(bytes, (24u - 23u) ^ 1u);
  bytes.push_back(static_cast<std::byte>(state.slot_index));
  variable(bytes, 1u);
  return bytes;
}

struct Updates {
  std::vector<net::RechargeField> fields;
  std::vector<net::RechargeState> states;

  static void record(void* context, net::RechargeField field,
                     const net::RechargeState& state) noexcept {
    auto& updates = *static_cast<Updates*>(context);
    updates.fields.push_back(field);
    updates.states.push_back(state);
  }
};

void decoder_preserves_width_and_observer_order() {
  net::RechargeState state{11, 22, 33};
  const auto maximum = std::numeric_limits<std::uint32_t>::max();
  const auto packet = sparse({maximum, 255, 9});
  net::PacketReader reader(packet);
  Updates updates;
  assert(net::decode_recharge_sparse(
             reader, state, {&updates, Updates::record}) == 0);
  assert(!reader.failed());
  assert(reader.cursor() == packet.size());
  assert((state == net::RechargeState{maximum, 255, 9}));
  assert((updates.fields == std::vector{net::RechargeField::counter,
                                        net::RechargeField::health,
                                        net::RechargeField::index}));
  assert((updates.states == std::vector{
      net::RechargeState{maximum, 22, 33},
      net::RechargeState{maximum, 255, 33},
      net::RechargeState{maximum, 255, 9}}));
}

void decoder_changes_only_present_fields() {
  net::RechargeState state{300, 80, 7};
  const Bytes health{std::byte{22}, std::byte{109}, std::byte{1}};
  net::PacketReader reader(health);
  assert(net::decode_recharge_sparse(reader, state) == 0);
  assert(!reader.failed());
  assert((state == net::RechargeState{300, 109, 7}));
  net::reset_recharge(state);
  assert(state == net::RechargeState{});
}

void decoder_keeps_unknown_payload_at_boundary() {
  const Bytes packet{std::byte{20}, std::byte{7}, std::byte{7},
                     std::byte{0x99}, std::byte{1}};
  net::PacketReader reader(packet);
  net::RechargeState state{};
  assert(net::decode_recharge_sparse(reader, state) == 27);
  assert(!reader.failed());
  assert(reader.cursor() == 3);
  assert((state == net::RechargeState{7, 0, 0}));

  const Bytes payload{std::byte{0x99}};
  net::PacketReader single(payload);
  assert(!net::decode_recharge_field(single, state, 27));
  assert(single.cursor() == 0 && !single.failed());
  assert(net::decode_recharge_field(single, state, 24));
  assert(state.slot_index == 0x99);
}

void decoder_recovers_extended_slot_fields() {
  Bytes packet;
  variable(packet, 22u ^ 1u);
  variable(packet, 0x12345u);
  variable(packet, (25u - 22u) ^ 1u);
  packet.push_back(std::byte{0xff});
  variable(packet, (26u - 25u) ^ 1u);
  // Indexed slot links use the same typed-u32 rotation as other entity
  // references. Indices are one-based and encoded as positive deltas.
  variable(packet, 3u);
  const auto append_handle = [&](std::uint32_t value) {
    const auto wire = std::rotr(value, 15);
    for (unsigned byte = 0; byte < 4; ++byte) {
      packet.push_back(
          static_cast<std::byte>(wire >> (byte * 8)));
    }
  };
  append_handle(32769);
  variable(packet, (8u - 2u) ^ 1u);
  append_handle(65537);
  variable(packet, 1u);
  variable(packet, 1u);

  net::RechargeState state{};
  net::PacketReader reader(packet);
  assert(net::decode_recharge_sparse(reader, state) == 0);
  assert(!reader.failed());
  assert(state.slot_recharge == 0x2345);
  assert(state.slot_flags == 3);
  assert(state.slot_petals[1] == 32769);
  assert(state.slot_petals[7] == 65537);
  assert(state.slot_petals[0] == 0 && state.slot_petals[2] == 0);
}

void decoder_stops_before_invalid_index_payload() {
  const Bytes packet{
      std::byte{27},  // outer field 26, delta 26 from field zero
      std::byte{8},  // nested index 9, delta 9 from zero
      std::byte{0x7f},
      std::byte{1},
  };
  net::RechargeState state{};
  net::PacketReader reader(packet);
  assert(net::decode_recharge_sparse(reader, state) == 26);
  assert(!reader.failed());
  // The invalid nested index tag is consumed, but its payload remains at the
  // boundary for a caller that owns a wider component decoder.
  assert(reader.cursor() == 2);
  assert(reader.read_byte() == 0x7f);
  const std::array<std::uint32_t, 8> empty_petals{};
  assert(state.slot_petals == empty_petals);
}

void truncated_packet_keeps_partial_value_and_failure() {
  const Bytes packet{std::byte{20}, std::byte{0x81}};
  net::PacketReader reader(packet);
  net::RechargeState state{300, 80, 7};
  assert(net::decode_recharge_sparse(reader, state) == 0);
  assert(reader.failed());
  assert((state == net::RechargeState{1, 80, 7}));

  const Bytes missing_health{std::byte{22}};
  net::PacketReader missing(missing_health);
  state = {300, 80, 7};
  assert(net::decode_recharge_sparse(missing, state) == 0);
  assert((state == net::RechargeState{300, 0, 7}));
  assert(missing.cursor() == 1 && missing.failed());

  net::PacketReader empty({});
  state = {300, 80, 7};
  assert(net::decode_recharge_sparse(empty, state) == 0);
  assert((state == net::RechargeState{300, 80, 7}));
  assert(empty.cursor() == 0 && empty.failed());
}

void world_owns_recharge_and_respects_generation() {
  WorldState world;
  const EntityHandle first{32769};
  const EntityHandle replacement{65537};
  const auto packet = sparse({300, 109, 7});
  net::PacketReader missing(packet);
  assert(world.apply_recharge_sparse(first, missing).mutation ==
         WorldMutation::ignored);
  assert(missing.cursor() == 0);

  assert(world.install(first) == WorldMutation::installed);
  const auto update = world.apply_recharge_sparse(first, packet);
  assert(update.mutation == WorldMutation::updated);
  assert(update.unknown_field == 0 && !update.packet_failed);
  assert(world.resolve(first)->recharge);
  assert((world.resolve(first)->recharge->state ==
          net::RechargeState{300, 109, 7}));
  assert(!world.resolve(first)->player && !world.resolve(first)->vitals);

  assert(world.apply_recharge_sparse(replacement, packet).mutation ==
         WorldMutation::ignored);
  assert(world.install(replacement) == WorldMutation::installed);
  assert(!world.resolve(first));
  assert(world.resolve(replacement) && !world.resolve(replacement)->recharge);
  assert(world.remove(replacement) == WorldMutation::removed);
  world.reset();
  assert(world.entity_count() == 0);
}

}  // namespace

int main() {
  decoder_preserves_width_and_observer_order();
  decoder_changes_only_present_fields();
  decoder_keeps_unknown_payload_at_boundary();
  decoder_recovers_extended_slot_fields();
  decoder_stops_before_invalid_index_payload();
  truncated_packet_keeps_partial_value_and_failure();
  world_owns_recharge_and_respects_generation();
}

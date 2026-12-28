#include "net/packet_reader.hpp"
#include "net/world_vitals_decode.hpp"
#include "world/world_state.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using Bytes = std::vector<std::byte>;
using florr::client::net::PacketReader;
using florr::client::net::WorldVitalsState;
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

Bytes sparse(std::initializer_list<std::pair<std::uint32_t, std::uint8_t>> fields) {
  Bytes bytes;
  std::uint32_t previous = 0;
  for (const auto [field, value] : fields) {
    assert(field > previous);
    variable(bytes, (field - previous) ^ 1u);
    bytes.push_back(static_cast<std::byte>(value));
    previous = field;
  }
  variable(bytes, 1);
  return bytes;
}

void decoder_updates_only_present_fields() {
  WorldVitalsState state{11, 22, 33, 44};
  const auto packet = sparse({{1, 101}, {3, 103}, {11, 111}});
  PacketReader reader(packet);
  assert(florr::client::net::decode_world_vitals_sparse(reader, state) == 0);
  assert(!reader.failed());
  assert((state == WorldVitalsState{101, 22, 103, 111}));

  const auto absent = sparse({{2, 202}});
  PacketReader absent_reader(absent);
  assert(florr::client::net::decode_world_vitals_sparse(absent_reader, state) == 0);
  assert((state == WorldVitalsState{101, 202, 103, 111}));
}

void decoder_stops_before_unknown_payload() {
  const Bytes packet{std::byte{4}, std::byte{0x99}, std::byte{1}};
  PacketReader reader(packet);
  WorldVitalsState state{};
  assert(florr::client::net::decode_world_vitals_sparse(reader, state) == 5);
  assert(!reader.failed());
  assert(reader.cursor() == 1);
  assert(state == WorldVitalsState{});
}

void decoder_distinguishes_absent_and_partial_sparse_tags() {
  const WorldVitalsState initial{11, 22, 33, 44};
  auto state = initial;
  PacketReader empty({});
  assert(florr::client::net::decode_world_vitals_sparse(empty, state) == 0);
  assert(state == initial && empty.cursor() == 0 && empty.failed());

  for (const auto tag : {std::byte{0}, std::byte{0x80}}) {
    const Bytes packet{tag};
    PacketReader reader(packet);
    state = initial;
    assert(florr::client::net::decode_world_vitals_sparse(reader, state) == 0);
    assert((state == WorldVitalsState{0, 22, 33, 44}));
    assert(reader.cursor() == 1 && reader.failed());
  }

  const Bytes overflow{std::byte{0x80}, std::byte{0x80}, std::byte{0x80},
                       std::byte{0x80}, std::byte{0x10}, std::byte{42},
                       std::byte{1}};
  PacketReader reader(overflow);
  state = initial;
  assert(florr::client::net::decode_world_vitals_sparse(reader, state) == 0);
  assert((state == WorldVitalsState{42, 22, 33, 44}));
  assert(reader.cursor() == overflow.size() && reader.failed());
}

void world_state_owns_vitals_and_respects_generation() {
  WorldState world;
  const EntityHandle first{32769};
  const EntityHandle replacement{65537};
  assert(world.install(first) == WorldMutation::installed);
  const auto packet = sparse({{1, 200}, {2, 17}, {3, 2}, {11, 255}});
  const auto update = world.apply_vitals_sparse(first, packet);
  assert(update.mutation == WorldMutation::updated);
  assert(update.unknown_field == 0 && !update.packet_failed);
  assert(world.resolve(first)->vitals);
  assert((world.resolve(first)->vitals->state == WorldVitalsState{200, 17, 2, 255}));

  const auto ignored = world.apply_vitals_sparse(replacement, packet);
  assert(ignored.mutation == WorldMutation::ignored);
  assert(world.install(replacement) == WorldMutation::installed);
  assert(!world.resolve(first));
  assert(world.resolve(replacement) && !world.resolve(replacement)->vitals);
}

}  // namespace

int main() {
  decoder_updates_only_present_fields();
  decoder_stops_before_unknown_payload();
  decoder_distinguishes_absent_and_partial_sparse_tags();
  world_state_owns_vitals_and_respects_generation();
}

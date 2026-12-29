#include "net/world_appearance_decode.hpp"
#include "world/world_state.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using florr::client::net::PacketReader;
using florr::client::world::EntityHandle;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;

struct SparsePacket {
  std::vector<std::byte> bytes;
  std::uint32_t previous{};

  void variable(std::uint32_t value) {
    do {
      const auto part = value & 127u;
      value >>= 7;
      bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
    } while (value);
  }

  void field(std::uint32_t value) {
    assert(value > previous);
    variable((value - previous) ^ 1u);
    previous = value;
  }

  void byte(std::uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); }

  void number(float value) {
    const auto bits = std::bit_cast<std::uint32_t>(value);
    for (unsigned index = 0; index < 4; ++index) {
      byte(static_cast<std::uint8_t>(bits >> (index * 8)));
    }
  }

  void finish() { variable(1); }
};

void decoder_fields_and_observer() {
  SparsePacket packet;
  packet.field(19);
  packet.byte(7);
  packet.field(20);
  packet.number(12.5f);
  packet.finish();

  florr::client::net::WorldRadiusState radius;
  florr::client::net::WorldStyleState style;
  unsigned radius_updates = 0;
  const auto radius_observer = florr::client::net::WorldRadiusObserver{
      .context = &radius_updates,
      .on_update =
          [](void* context, florr::client::net::WorldRadiusField field,
             const florr::client::net::WorldRadiusState&) noexcept {
            if (field == florr::client::net::WorldRadiusField::radius) {
              ++*static_cast<unsigned*>(context);
            }
          }};
  PacketReader reader(packet.bytes);
  assert(florr::client::net::decode_radius_sparse(
             reader, radius, radius_observer) == 0);
  assert(radius.flags == 7 && radius.radius == 12.5f);
  assert(radius_updates == 1 && reader.cursor() == packet.bytes.size());

  SparsePacket repeated;
  repeated.field(20);
  repeated.number(12.5f);
  repeated.finish();
  for (unsigned update = 0; update < 2; ++update) {
    PacketReader repeated_reader(repeated.bytes);
    assert(florr::client::net::decode_radius_sparse(
               repeated_reader, radius, radius_observer) == 0);
    assert(repeated_reader.cursor() == repeated.bytes.size());
  }
  assert(radius_updates == 3);

  SparsePacket style_packet;
  style_packet.field(27);
  style_packet.byte(11);
  style_packet.field(28);
  style_packet.byte(13);
  style_packet.finish();
  PacketReader style_reader(style_packet.bytes);
  assert(florr::client::net::decode_style_sparse(style_reader, style) == 0);
  assert(style.layer == 11 && style.flags == 13);
}

void world_components_and_pending() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install(handle) == WorldMutation::installed);

  SparsePacket packet;
  packet.field(19);
  packet.byte(3);
  packet.field(20);
  packet.number(8.25f);
  packet.field(27);
  packet.byte(5);
  packet.field(28);
  packet.byte(6);
  packet.finish();
  const auto update = world.apply_sparse(handle, packet.bytes);
  assert(update.mutation == WorldMutation::updated);
  assert(!update.packet_failed && update.unknown_field == 0);

  const auto* entity = world.resolve(handle);
  assert(entity && entity->radius && entity->style);
  assert(entity->radius->state.flags == 3);
  assert(entity->radius->state.radius == 8.25f);
  assert(entity->radius->animation.target == 8.25f);
  assert(entity->radius->pending == 8.25f);
  assert(entity->radius->update_serial == 1);
  assert(entity->style->state.layer == 5 && entity->style->state.flags == 6);
  assert(entity->style->visible);

  SparsePacket repeated;
  repeated.field(20);
  repeated.number(8.25f);
  repeated.finish();
  assert(world.apply_sparse(handle, repeated.bytes).mutation ==
         WorldMutation::updated);
  assert(world.resolve(handle)->radius->update_serial == 2);
  assert(world.resolve(handle)->radius->pending == 8.25f);

  SparsePacket unknown;
  unknown.field(22);
  unknown.byte(0xa5);
  PacketReader reader(unknown.bytes);
  const auto unknown_update = world.apply_sparse(handle, reader);
  assert(unknown_update.mutation == WorldMutation::ignored);
  assert(unknown_update.unknown_field == 22);
  assert(!unknown_update.packet_failed && reader.cursor() == 1);
  assert(reader.read_byte() == 0xa5);

  const EntityHandle replacement{65537};
  assert(world.install(replacement) == WorldMutation::installed);
  assert(!world.resolve(replacement)->radius && !world.resolve(replacement)->style);
  assert(world.apply_radius_sparse(replacement, packet.bytes).unknown_field == 27);
  assert(world.resolve(replacement)->radius);
  world.reset();
  assert(world.entity_count() == 0);
}

void direct_boundaries() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install(handle) == WorldMutation::installed);

  SparsePacket truncated;
  truncated.field(20);
  const auto radius = world.apply_radius_sparse(handle, truncated.bytes);
  assert(radius.mutation == WorldMutation::updated && radius.packet_failed);
  assert(radius.unknown_field == 0);
  assert(world.resolve(handle)->radius->state.radius == 0.0f);

  SparsePacket style_truncated;
  style_truncated.field(27);
  const auto style = world.apply_style_sparse(handle, style_truncated.bytes);
  assert(style.mutation == WorldMutation::updated && style.packet_failed);
  assert(world.resolve(handle)->style->state.layer == 0);

  SparsePacket unknown;
  unknown.field(1);
  unknown.byte(0xa5);
  PacketReader reader(unknown.bytes);
  const auto result = world.apply_radius_sparse(handle, reader);
  assert(result.mutation == WorldMutation::updated &&
         result.unknown_field == 1 && !result.packet_failed);
  assert(reader.cursor() == 1 && reader.read_byte() == 0xa5);
}

}  // namespace

int main() {
  decoder_fields_and_observer();
  world_components_and_pending();
  direct_boundaries();
}

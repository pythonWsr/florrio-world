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
    variable((value - previous) ^ 1u);
    previous = value;
  }

  void byte(std::uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); }

  void fixed(std::uint32_t value, unsigned count) {
    for (unsigned index = 0; index < count; ++index) {
      byte(static_cast<std::uint8_t>(value >> (index * 8)));
    }
  }

  void number(float value) { fixed(std::bit_cast<std::uint32_t>(value), 4); }
  void finish() { variable(1); }
};

void mixed_components() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install(handle) == WorldMutation::installed);
  world.begin_web_update();
  SparsePacket packet;
  packet.field(1);
  packet.byte(201);
  packet.field(2);
  packet.byte(77);
  packet.field(3);
  packet.byte(3);
  packet.field(6);
  packet.byte(59);
  packet.field(7);
  packet.byte(128);
  packet.field(8);
  packet.variable(0x123456);
  packet.field(11);
  packet.byte(92);
  packet.field(21);
  packet.variable(0x1fffffff);
  packet.field(23);
  packet.byte(55);
  packet.field(24);
  packet.byte(7);
  packet.field(29);
  packet.number(14.5f);
  packet.field(30);
  packet.number(-3.25f);
  packet.field(32);
  packet.fixed(16384, 2);
  packet.field(60);
  packet.byte(2);
  packet.finish();
  const auto end = packet.bytes.size();
  packet.byte(0xa5);

  PacketReader reader(packet.bytes);
  const auto update = world.apply_sparse(handle, reader);
  assert(update.mutation == WorldMutation::updated);
  assert(!update.packet_failed && update.unknown_field == 0);
  assert(update.cursor == end && reader.cursor() == end);
  assert(update.bit_cursor == 0 && reader.read_byte() == 0xa5);
  const auto* entity = world.resolve(handle);
  assert(entity && entity->vitals && entity->player && entity->recharge &&
         entity->transform && entity->web);
  assert(entity->vitals->state.health == 201);
  assert(entity->vitals->state.shield == 77);
  assert(entity->vitals->state.health_flags == 3);
  assert(entity->vitals->state.mana == 92);
  assert(entity->player->owner == handle);
  assert(entity->player->state.type == 1 && entity->player->state.rarity == 0);
  assert(entity->player->state.gaze == 59 && entity->player->state.byte == 128);
  assert(entity->player->state.flags == 0x123456);
  assert(entity->recharge->state.slot_counter == 0x1fffffff);
  assert(entity->recharge->state.slot_health == 55);
  assert(entity->recharge->state.slot_index == 7);
  assert(entity->transform->state.x == 14.5f);
  assert(entity->transform->state.y == -3.25f);
  const auto angle = 16384.0 * 0x1.922147658a371p-14;
  assert(entity->transform->state.angle == angle);
  const auto& animation = entity->transform->transform.animation;
  assert(animation.pending_x == 14.5 && animation.pending_y == -3.25);
  assert(animation.pending_angle == angle);
  assert(!entity->transform->transform.resolved);
  assert(world.web_value(handle) == 2 && world.web_count() == 1);

  auto& transform = world.resolve(handle)->transform->transform;
  transform.animation.pending_x.reset();
  transform.resolved = true;
  SparsePacket unchanged;
  unchanged.field(29);
  unchanged.number(14.5f);
  unchanged.finish();
  (void)world.apply_sparse(handle, unchanged.bytes);
  assert(transform.resolved && !transform.animation.pending_x);

  const auto epoch = entity->web->attached_tick;
  const EntityHandle other{32770};
  assert(world.install(other) == WorldMutation::installed);
  SparsePacket web;
  web.field(60);
  web.byte(1);
  web.finish();
  assert(world.apply_sparse(other, web.bytes).mutation == WorldMutation::updated);
  assert(world.web(other)->attached_tick == epoch);
  assert(world.web_count() == 2);
}

void lazy_components_and_unknown_boundary() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install(handle) == WorldMutation::installed);
  const std::array terminator{std::byte{1}, std::byte{0xa5}};
  PacketReader empty(terminator);
  const auto no_fields = world.apply_sparse(handle, empty);
  assert(no_fields.mutation == WorldMutation::ignored);
  assert(no_fields.cursor == 1 && !no_fields.packet_failed);
  const auto* entity = world.resolve(handle);
  assert(!entity->player && !entity->vitals && !entity->recharge &&
         !entity->transform && !entity->web);

  SparsePacket packet;
  packet.field(7);
  packet.byte(49);
  packet.field(9);
  packet.byte(0xa5);
  PacketReader reader(packet.bytes);
  const auto update = world.apply_sparse(handle, reader);
  assert(update.mutation == WorldMutation::updated && update.unknown_field == 9);
  assert(!update.packet_failed && update.cursor == 3);
  assert(reader.read_byte() == 0xa5);
  assert(entity->player && entity->player->state.byte == 49);
  assert(!entity->vitals && !entity->recharge && !entity->transform && !entity->web);

  const EntityHandle untouched{32770};
  assert(world.install(untouched) == WorldMutation::installed);
  const std::array unknown{std::byte{5}, std::byte{0xa5}};
  const auto unknown_update = world.apply_sparse(untouched, unknown);
  assert(unknown_update.mutation == WorldMutation::ignored);
  assert(unknown_update.unknown_field == 4 && unknown_update.cursor == 1);
  assert(!world.resolve(untouched)->player && !world.resolve(untouched)->vitals);
}

void missing_and_truncated_input() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install(handle) == WorldMutation::installed);
  const std::array truncated_tag{std::byte{0x80}};
  PacketReader tag_reader(truncated_tag);
  const auto tag = world.apply_sparse(handle, tag_reader);
  assert(tag.mutation == WorldMutation::updated && tag.packet_failed);
  assert(tag.unknown_field == 0 && tag.cursor == 1);
  assert(world.resolve(handle)->vitals->state.health == 0);
  assert(!world.resolve(handle)->player);

  SparsePacket packet;
  packet.field(1);
  packet.byte(89);
  const auto missing_terminator = world.apply_sparse(handle, packet.bytes);
  assert(missing_terminator.mutation == WorldMutation::updated);
  assert(missing_terminator.packet_failed && missing_terminator.cursor == 2);
  assert(world.resolve(handle)->vitals->state.health == 89);
  assert(world.resolve(handle)->vitals->state.shield == 0);

  assert(world.install_player(handle, {.flags = 42}) == WorldMutation::updated);
  const std::array missing_payload{std::byte{9}};
  const auto payload = world.apply_sparse(handle, missing_payload);
  assert(payload.mutation == WorldMutation::updated && payload.packet_failed);
  assert(payload.cursor == 1 && payload.unknown_field == 0);
  assert(world.resolve(handle)->player->state.flags == 0);
  assert(!world.resolve(handle)->recharge && !world.resolve(handle)->transform);

  const std::array overflow_tag{
      std::byte{0x80}, std::byte{0x80}, std::byte{0x80}, std::byte{0x80},
      std::byte{0x10}, std::byte{42}, std::byte{1}};
  const auto overflow = world.apply_sparse(handle, overflow_tag);
  assert(overflow.packet_failed && overflow.mutation == WorldMutation::updated);
  assert(overflow.cursor == 7 && overflow.unknown_field == 0);
  assert(world.resolve(handle)->vitals->state.health == 42);

  SparsePacket transform;
  transform.field(29);
  transform.number(10);
  transform.field(30);
  transform.number(20);
  transform.finish();
  (void)world.apply_sparse(handle, transform.bytes);
  const std::array short_floats{std::byte{28}, std::byte{0}};
  const auto partial = world.apply_sparse(handle, short_floats);
  assert(partial.packet_failed && partial.cursor == 2);
  assert(partial.mutation == WorldMutation::updated && partial.unknown_field == 0);
  assert(world.resolve(handle)->transform->state.x == 0);
  assert(world.resolve(handle)->transform->state.y == 0);

  const EntityHandle untouched{32770};
  assert(world.install(untouched) == WorldMutation::installed);
  const auto empty = world.apply_sparse(untouched, std::span<const std::byte>{});
  assert(empty.mutation == WorldMutation::ignored && empty.packet_failed);
  assert(empty.unknown_field == 0 && empty.cursor == 0);
  assert(!world.resolve(untouched)->vitals && !world.resolve(untouched)->player);

  const std::array unaligned{std::byte{0xff}, std::byte{0}, std::byte{73},
                            std::byte{1}};
  PacketReader bit_reader(unaligned, 0, 4);
  const auto aligned = world.apply_sparse(untouched, bit_reader);
  assert(aligned.mutation == WorldMutation::updated && !aligned.packet_failed);
  assert(aligned.cursor == 4 && aligned.bit_cursor == 0);
  assert(world.resolve(untouched)->vitals->state.health == 73);
}

void generation_and_reset() {
  WorldState world;
  const EntityHandle old{32769};
  const EntityHandle current{65537};
  assert(world.install(old) == WorldMutation::installed);
  SparsePacket packet;
  packet.field(7);
  packet.byte(54);
  packet.field(60);
  packet.byte(2);
  packet.finish();
  assert(world.apply_sparse(old, packet.bytes).mutation == WorldMutation::updated);
  assert(world.install(current) == WorldMutation::installed);
  assert(world.web_count() == 0);
  PacketReader stale(packet.bytes);
  const auto ignored = world.apply_sparse(old, stale);
  assert(ignored.mutation == WorldMutation::ignored);
  assert(!ignored.packet_failed && ignored.cursor == 0 && stale.cursor() == 0);
  assert(!world.resolve(current)->player && !world.resolve(current)->web);
  assert(world.apply_sparse(EntityHandle{1}, packet.bytes).mutation ==
         WorldMutation::ignored);
  world.reset();
  assert(world.entity_count() == 0 && world.web_count() == 0);
}

void single_field_boundaries() {
  namespace net = florr::client::net;
  const std::array bytes{std::byte{99}, std::byte{42}};
  PacketReader reader(bytes);
  net::PlayerByteState player;
  net::WorldVitalsState vitals;
  assert(!net::decode_player_byte_field(reader, player, 1));
  assert(!net::decode_world_vitals_field(reader, vitals, 6));
  assert(reader.cursor() == 0);
  assert(net::decode_player_byte_field(reader, player, 6));
  assert(net::decode_world_vitals_field(reader, vitals, 11));
  assert(player.gaze == 99 && vitals.mana == 42);
  assert(reader.cursor() == 2 && !reader.failed());
}

}  // namespace

int main() {
  mixed_components();
  lazy_components_and_unknown_boundary();
  missing_and_truncated_input();
  generation_and_reset();
  single_field_boundaries();
}

#include "net/world_view_decode.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace {

using namespace florr::client::net;
using Bytes = std::vector<std::byte>;

struct Packet {
  Bytes bytes;
  std::uint32_t previous{};

  void byte(std::uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); }
  void variable(std::uint32_t value) {
    do {
      const auto part = value & 127u;
      value >>= 7;
      byte(static_cast<std::uint8_t>(part | (value ? 128u : 0u)));
    } while (value);
  }
  void fixed(std::uint32_t value) {
    for (unsigned index = 0; index < 4; ++index) {
      byte(static_cast<std::uint8_t>(value >> (index * 8)));
    }
  }
  void handle(std::uint32_t value) { fixed(std::rotl(value, 17)); }
  void number(float value) { fixed(std::bit_cast<std::uint32_t>(value)); }
  void text(std::string_view value) {
    for (const auto character : value) byte(static_cast<std::uint8_t>(character));
    byte(0);
  }
  void field(std::uint32_t value) {
    variable((value - previous) ^ 1u);
    previous = value;
  }
  void finish() { variable(1); }
};

Packet full_packet() {
  Packet packet;
  packet.handle(65538);
  packet.variable(1);
  packet.variable(84);
  packet.byte(9);
  packet.byte(0xff);
  packet.text("Inviter");
  packet.number(111.25f);
  packet.variable(3);
  packet.handle(32769);
  packet.handle(0);
  packet.handle(65538);
  packet.byte(0xfd);
  packet.text("TAG");
  packet.text("Guild");
  packet.number(-222.75f);
  packet.number(1.5f);
  packet.byte(7);
  return packet;
}

struct Observations {
  std::vector<WorldViewField> fields;
  std::vector<WorldViewUpdateMode> modes;
  std::vector<float> camera_x;

  WorldViewObserver observer() noexcept {
    return {.context = this,
            .on_update = [](void* context, WorldViewField field,
                            const WorldViewState& state,
                            WorldViewUpdateMode mode) noexcept {
              auto& observations = *static_cast<Observations*>(context);
              observations.fields.push_back(field);
              observations.modes.push_back(mode);
              if (field == WorldViewField::camera_x) {
                observations.camera_x.push_back(state.camera_x);
              }
            }};
  }
};

void full_state_and_ownership() {
  auto packet = full_packet();
  PacketReader reader(packet.bytes);
  WorldViewState state;
  Observations observations;
  assert(state.zoom == 1 && std::get<std::string>(state.death_source).empty());
  assert(decode_view_full(reader, state, observations.observer()).complete());
  assert(!reader.failed() && reader.remaining() == 0 && reader.bit_cursor() == 0);
  assert(state.follow_handle == 65538);
  assert((std::get<WorldViewMobSource>(state.death_source) ==
          WorldViewMobSource{84, 9}));
  assert(state.squad_inviter == "Inviter");
  assert(state.camera_x == 111.25f && state.camera_y == -222.75f);
  assert((state.referenced_entities ==
          std::vector<std::uint32_t>{32769, 0, 65538}));
  assert((state.guild_invite == WorldViewGuildInvite{"TAG", "Guild"}));
  assert(state.zoom == 1.5f && state.flags == 7);
  const std::array order{
      WorldViewField::follow, WorldViewField::death_source,
      WorldViewField::squad_inviter, WorldViewField::camera_x,
      WorldViewField::referenced_entities, WorldViewField::guild_invite,
      WorldViewField::camera_y, WorldViewField::zoom, WorldViewField::flags};
  assert(std::equal(order.begin(), order.end(), observations.fields.begin(),
                    observations.fields.end()));
  for (auto mode : observations.modes) assert(mode == WorldViewUpdateMode::full);
  packet.bytes.assign(packet.bytes.size(), std::byte{});
  assert(state.squad_inviter == "Inviter");
  assert((state.guild_invite == WorldViewGuildInvite{"TAG", "Guild"}));
  reset_world_view(state);
  assert(state == WorldViewState{});
}

void sparse_updates_and_reference_resize() {
  WorldViewState state;
  auto full = full_packet();
  PacketReader initial(full.bytes);
  assert(decode_view_full(initial, state).complete());

  Packet packet;
  packet.field(44);
  packet.handle(32769);
  packet.field(45);
  packet.variable(0);
  packet.text("A literal death source");
  packet.field(46);
  packet.byte(0xfe);
  packet.field(47);
  packet.number(111.25f);
  packet.field(48);
  packet.variable(4);
  Packet references;
  references.field(2);
  references.handle(65539);
  references.field(4);
  references.handle(32772);
  references.finish();
  packet.bytes.insert(packet.bytes.end(), references.bytes.begin(),
                      references.bytes.end());
  packet.field(49);
  packet.byte(0);
  packet.field(50);
  packet.number(5);
  packet.field(51);
  packet.number(2);
  packet.field(52);
  packet.byte(4);
  packet.finish();

  PacketReader reader(packet.bytes);
  Observations observations;
  assert(decode_view_sparse(reader, state, observations.observer()).complete());
  assert(!reader.failed() && reader.remaining() == 0);
  assert(state.follow_handle == 32769 && state.flags == 4);
  assert(std::get<std::string>(state.death_source) == "A literal death source");
  assert(!state.squad_inviter && !state.guild_invite);
  assert((state.referenced_entities ==
          std::vector<std::uint32_t>{32769, 65539, 65538, 32772}));
  assert(state.camera_x == 111.25f && state.camera_y == 5 && state.zoom == 2);
  assert(observations.fields.size() == 9);
  assert(observations.camera_x == std::vector<float>{111.25f});
  for (auto mode : observations.modes) {
    assert(mode == WorldViewUpdateMode::sparse);
  }

  Packet shrink;
  shrink.variable(2);
  shrink.finish();
  PacketReader shrink_reader(shrink.bytes);
  assert(decode_view_field(shrink_reader, state, 48).complete());
  assert((state.referenced_entities == std::vector<std::uint32_t>{32769, 65539}));
  Packet clear;
  clear.variable(0);
  PacketReader clear_reader(clear.bytes);
  assert(decode_view_field(clear_reader, state, 48).complete());
  assert(state.referenced_entities.empty() && clear_reader.remaining() == 0);
}

void variants_and_bits() {
  WorldViewState state;
  for (const auto code : {0u, 255u, 256u, 0xffffffffu}) {
    Packet packet;
    packet.variable(2);
    packet.variable(code);
    PacketReader reader(packet.bytes);
    assert(decode_view_field(reader, state, 45).complete());
    assert(std::get<WorldViewSpecialSource>(state.death_source).code ==
           static_cast<std::uint8_t>(code));
    assert(reader.remaining() == 0);
  }
  for (const auto tag : {3u, 127u, 0xffffffffu}) {
    const auto before = state.death_source;
    Packet packet;
    packet.variable(tag);
    packet.byte(0xa5);
    PacketReader reader(packet.bytes);
    assert(decode_view_field(reader, state, 45).complete());
    assert(state.death_source == before && reader.read_byte() == 0xa5);
  }
  for (const auto pair : {WorldViewMobSource{0, 9}, WorldViewMobSource{85, 1},
                          WorldViewMobSource{84, 10}}) {
    Packet packet;
    packet.variable(1);
    packet.variable(pair.type);
    if (pair.type) packet.byte(pair.rarity);
    PacketReader reader(packet.bytes);
    assert(decode_view_field(reader, state, 45).complete());
    assert((std::get<WorldViewMobSource>(state.death_source) ==
            WorldViewMobSource{}));
  }
  Packet adjacent_bits;
  adjacent_bits.byte(0b01000000);
  adjacent_bits.text("from-bit-six");
  PacketReader reader(adjacent_bits.bytes, 0, 6);
  assert(decode_view_field(reader, state, 46).complete());
  assert(state.squad_inviter == "from-bit-six");
  assert(reader.remaining() == 0 && reader.bit_cursor() == 0);

  Packet shared;
  shared.byte(0b01000000);
  PacketReader shared_reader(shared.bytes, 0, 5);
  assert(decode_view_field(shared_reader, state, 46).complete());
  assert(!state.squad_inviter && shared_reader.bit_cursor() == 6);
  assert(decode_view_field(shared_reader, state, 49).complete());
  assert(state.guild_invite && state.guild_invite->tag.empty() &&
         state.guild_invite->name.empty());
  assert(shared_reader.failed() && shared_reader.cursor() == 1 &&
         shared_reader.bit_cursor() == 0);
}

void boundaries_and_incremental_failure() {
  WorldViewState state;
  Packet unknown;
  unknown.field(53);
  unknown.byte(0xa5);
  PacketReader unknown_reader(unknown.bytes);
  const auto unrecognized = decode_view_sparse(unknown_reader, state);
  assert(unrecognized.status == WorldViewDecodeStatus::unknown_field);
  assert(unrecognized.field == 53 && unknown_reader.cursor() == 1);
  assert(unknown_reader.read_byte() == 0xa5 && !unknown_reader.failed());

  Packet limited;
  limited.variable(maximum_view_references + 1);
  limited.byte(0xa5);
  PacketReader limited_reader(limited.bytes);
  const auto oversized = decode_view_field(limited_reader, state, 48);
  assert(oversized.status == WorldViewDecodeStatus::reference_limit);
  assert(oversized.field == 48 && state.referenced_entities.empty());
  assert(limited_reader.read_byte() == 0xa5);

  Packet invalid;
  invalid.variable(2);
  invalid.field(3);
  invalid.handle(32769);
  PacketReader invalid_reader(invalid.bytes);
  const auto invalid_result = decode_view_field(invalid_reader, state, 48);
  assert(invalid_result.status ==
         WorldViewDecodeStatus::invalid_reference_index);
  assert(invalid_result.field == 48 && state.referenced_entities.size() == 2);
  assert(invalid_reader.read_entity_handle() == 32769);

  Packet short_float;
  short_float.byte(7);
  PacketReader short_reader(short_float.bytes);
  assert(decode_view_field(short_reader, state, 47).complete());
  assert(state.camera_x == 0 && short_reader.cursor() == 0 &&
         short_reader.failed());
  assert(decode_view_field(short_reader, state, 52).complete());
  assert(state.flags == 7 && short_reader.cursor() == 1);

  const auto original = full_packet();
  for (std::size_t length = 0; length < original.bytes.size(); ++length) {
    PacketReader reader(std::span(original.bytes).first(length));
    WorldViewState partial;
    const auto result = decode_view_full(reader, partial);
    assert(result.complete() || result.status ==
                                    WorldViewDecodeStatus::reference_limit);
    assert(reader.failed() || !result.complete());
    assert(reader.cursor() <= length + 1);
  }
  PacketReader empty({});
  state.flags = 255;
  assert(decode_view_full(empty, state).complete());
  assert(empty.failed() && state.flags == 0 && state.zoom == 0);
  assert(state.follow_handle == 0 && state.referenced_entities.empty());
  assert(!state.squad_inviter && !state.guild_invite);
}

void repeated_camera_updates_and_normalization() {
  WorldViewState state;
  Observations observations;
  for (const auto value : {12.5f, 12.5f, std::numeric_limits<float>::infinity(),
                           std::numeric_limits<float>::quiet_NaN(),
                           std::numeric_limits<float>::denorm_min(), -0.0f}) {
    Packet packet;
    packet.number(value);
    PacketReader reader(packet.bytes);
    assert(decode_view_field(reader, state, 47, observations.observer())
               .complete());
    assert(!reader.failed());
  }
  assert((observations.camera_x ==
          std::vector<float>{12.5f, 12.5f, 0, 0, 0, 0}));
  assert(!std::signbit(state.camera_x));
}

}  // namespace

int main() {
  full_state_and_ownership();
  sparse_updates_and_reference_resize();
  variants_and_bits();
  boundaries_and_incremental_failure();
  repeated_camera_updates_and_normalization();
}

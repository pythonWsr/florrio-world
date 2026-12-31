#include "net/world_view_decode.hpp"

#include <utility>

namespace florr::client::net {
namespace {

void read_death_source(PacketReader& reader,
                       WorldViewDeathSource& source) noexcept {
  switch (reader.read_varuint32()) {
    case 0:
      source = std::string(reader.read_cstring());
      break;
    case 1: {
      const auto value = reader.read_mob_pair();
      source = WorldViewMobSource{value.type, value.rarity};
      break;
    }
    case 2:
      source = WorldViewSpecialSource{
          static_cast<std::uint8_t>(reader.read_varuint32())};
      break;
    default:
      break;
  }
}

void read_squad_inviter(PacketReader& reader,
                        std::optional<std::string>& inviter) noexcept {
  if (reader.read_bit()) {
    inviter = std::string(reader.read_cstring());
  } else {
    inviter.reset();
  }
}

void read_guild_invite(
    PacketReader& reader,
    std::optional<WorldViewGuildInvite>& invite) noexcept {
  if (reader.read_bit()) {
    WorldViewGuildInvite value;
    value.tag = reader.read_cstring();
    value.name = reader.read_cstring();
    invite = std::move(value);
  } else {
    invite.reset();
  }
}

WorldViewDecodeResult read_references(
    PacketReader& reader, std::vector<std::uint32_t>& references,
    WorldViewUpdateMode mode, WorldViewReferenceObserver observer) noexcept {
  const auto count = reader.read_varuint32();
  if (count > maximum_view_references) {
    return {WorldViewDecodeStatus::reference_limit, 48};
  }
  references.resize(count);
  observer.resize(count);
  if (!count) return {};
  if (mode == WorldViewUpdateMode::full) {
    for (std::size_t index = 0; index < references.size(); ++index) {
      references[index] = observer.assign(index, reader.read_entity_handle());
    }
    return {};
  }

  std::uint32_t index = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return {};
    index += delta;
    if (!index || index > references.size()) {
      return {WorldViewDecodeStatus::invalid_reference_index, 48};
    }
    references[index - 1] =
        observer.assign(index - 1, reader.read_entity_handle());
  }
}

}  // namespace

WorldViewDecodeResult decode_view_full(
    PacketReader& reader, WorldViewState& state,
    WorldViewObserver observer, WorldViewReferenceObserver references) noexcept {
  constexpr auto mode = WorldViewUpdateMode::full;
  state.follow_handle = references.assign(std::nullopt, reader.read_entity_handle());
  observer.notify(WorldViewField::follow, state, mode);
  read_death_source(reader, state.death_source);
  observer.notify(WorldViewField::death_source, state, mode);
  read_squad_inviter(reader, state.squad_inviter);
  observer.notify(WorldViewField::squad_inviter, state, mode);
  state.camera_x = reader.read_finite_float32();
  observer.notify(WorldViewField::camera_x, state, mode);
  const auto decoded_references =
      read_references(reader, state.referenced_entities, mode, references);
  if (!decoded_references.complete()) return decoded_references;
  observer.notify(WorldViewField::referenced_entities, state, mode);
  read_guild_invite(reader, state.guild_invite);
  observer.notify(WorldViewField::guild_invite, state, mode);
  state.camera_y = reader.read_finite_float32();
  observer.notify(WorldViewField::camera_y, state, mode);
  state.zoom = reader.read_finite_float32();
  observer.notify(WorldViewField::zoom, state, mode);
  state.flags = reader.read_byte();
  observer.notify(WorldViewField::flags, state, mode);
  return {};
}

WorldViewDecodeResult decode_view_field(
    PacketReader& reader, WorldViewState& state, std::uint32_t field,
    WorldViewObserver observer, WorldViewReferenceObserver references) noexcept {
  constexpr auto mode = WorldViewUpdateMode::sparse;
  WorldViewField changed{};
  switch (field) {
    case 44:
      state.follow_handle =
          references.assign(std::nullopt, reader.read_entity_handle());
      changed = WorldViewField::follow;
      break;
    case 45:
      read_death_source(reader, state.death_source);
      changed = WorldViewField::death_source;
      break;
    case 46:
      read_squad_inviter(reader, state.squad_inviter);
      changed = WorldViewField::squad_inviter;
      break;
    case 47:
      state.camera_x = reader.read_finite_float32();
      changed = WorldViewField::camera_x;
      break;
    case 48: {
      const auto result =
          read_references(reader, state.referenced_entities, mode, references);
      if (!result.complete()) return result;
      changed = WorldViewField::referenced_entities;
      break;
    }
    case 49:
      read_guild_invite(reader, state.guild_invite);
      changed = WorldViewField::guild_invite;
      break;
    case 50:
      state.camera_y = reader.read_finite_float32();
      changed = WorldViewField::camera_y;
      break;
    case 51:
      state.zoom = reader.read_finite_float32();
      changed = WorldViewField::zoom;
      break;
    case 52:
      state.flags = reader.read_byte();
      changed = WorldViewField::flags;
      break;
    default:
      return {WorldViewDecodeStatus::unknown_field, field};
  }
  observer.notify(changed, state, mode);
  return {};
}

WorldViewDecodeResult decode_view_sparse(
    PacketReader& reader, WorldViewState& state,
    WorldViewObserver observer, WorldViewReferenceObserver references) noexcept {
  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return {};
    field += delta;
    const auto result =
        decode_view_field(reader, state, field, observer, references);
    if (!result.complete()) return result;
  }
}

void reset_world_view(WorldViewState& state) noexcept { state = {}; }

}  // namespace florr::client::net

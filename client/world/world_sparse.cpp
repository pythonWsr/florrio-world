#include "world/world_state.hpp"

namespace florr::client::world {

WorldSparseUpdate WorldState::apply_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  WorldSparseUpdate result;
  const auto finish = [&]() noexcept {
    result.packet_failed = reader.failed();
    result.cursor = reader.cursor();
    result.bit_cursor = reader.bit_cursor();
    return result;
  };
  auto* entity = resolve(handle);
  if (!entity) return finish();

  std::uint32_t field = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) break;
    field += delta;
    switch (field) {
      case 1:
      case 2:
      case 3:
      case 11:
        if (!entity->vitals) entity->vitals.emplace();
        (void)net::decode_world_vitals_field(reader, entity->vitals->state, field);
        break;
      case 6:
      case 7:
      case 8:
        if (!entity->player) {
          entity->player =
              EntityState::PlayerByteComponent{.owner = entity->handle};
        }
        (void)net::decode_player_byte_field(reader, entity->player->state, field);
        break;
      case 21:
      case 23:
      case 24:
        if (!entity->recharge) entity->recharge.emplace();
        (void)net::decode_recharge_field(reader, entity->recharge->state, field);
        break;
      case 19:
      case 20:
        if (!entity->radius) entity->radius.emplace();
        (void)net::decode_appearance_field(
            reader, entity->radius->state, field,
            observe_radius_changes(*entity->radius));
        break;
      case 27:
      case 28:
        if (!entity->style) entity->style.emplace();
        (void)net::decode_appearance_field(reader, entity->style->state, field);
        break;
      case 29:
      case 30:
      case 32: {
        if (!entity->transform) entity->transform.emplace();
        auto& component = *entity->transform;
        (void)net::decode_transform_field(
            reader, component.state, field,
            observe_transform_changes(component.transform));
        break;
      }
      case 60:
        (void)set_web_value(handle, reader.read_byte());
        break;
      default:
        result.unknown_field = field;
        return finish();
    }
    result.mutation = WorldMutation::updated;
  }
  return finish();
}

WorldSparseUpdate WorldState::apply_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_sparse(handle, reader);
}

}  // namespace florr::client::world

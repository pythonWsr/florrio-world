#include "app/session.hpp"
#include "app/session_limits.hpp"
#include "app/world_projection.hpp"
#include "wire/combat_projection.hpp"
#include "wire/npc_projection.hpp"
#include "wire/projection.hpp"
#include "wire/pyramid_projection.hpp"
#include "wire/scoreboard_projection.hpp"
#include "wire/social.hpp"
#include "world/level_stats.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace florr::app {

PublishEvents::PublishEvents(world::WorldRead world, std::uint64_t cursor) : floor(cursor) {
  for (auto next = world->events_after(floor); next != world->events().end(); ++next) {
    const auto& event = *next;
    const auto impact = [&](const auto& payload) {
      impacts.push_back({event.sequence, event.entity, world::event::feedback(payload)});
    };
    if (const auto* health = event.get<world::event::HealthChange>()) impact(*health);
    else if (const auto* hit = event.get<world::event::DamageHit>()) impact(*hit);
    else if (const auto* sponge = event.get<world::event::SpongeHit>()) impact(*sponge);
    else if (const auto* shield = event.get<world::event::ShieldAbsorb>()) impact(*shield);
    else if (const auto* blocked = event.get<world::event::DamageBlocked>()) impact(*blocked);
    else if (event.is<world::event::NpcChat>() || event.is<world::event::LightningArc>() ||
             event.is<world::event::DamageDodged>()) {
      effects.push_back(&event);
    } else if (event.is<world::event::Pickup>() || event.is<world::event::DropMerged>()) {
      drops.push_back(&event);
    }
  }
  std::sort(drops.begin(), drops.end(), [](const auto* a, const auto* b) {
    return a->entity != b->entity ? a->entity < b->entity : a->sequence < b->sequence;
  });
  std::size_t max_slot = 0;
  for (const auto& item : impacts) {
    if (static_cast<std::size_t>(item.entity.slot) >= max_slot) {
      max_slot = static_cast<std::size_t>(item.entity.slot) + 1;
    }
  }
  impact_head_by_slot.assign(max_slot, invalid_impact);
  impact_next.assign(impacts.size(), invalid_impact);
  for (std::uint32_t idx = 0; idx < static_cast<std::uint32_t>(impacts.size()); ++idx) {
    const auto slot = impacts[idx].entity.slot;
    impact_next[idx] = impact_head_by_slot[slot];
    impact_head_by_slot[slot] = idx;
  }
}

std::span<const PublishEvents::Impact> PublishEvents::feedback_after(std::uint64_t cursor) const {
  if (cursor == floor) return impacts;
  return {std::ranges::upper_bound(impacts, cursor, {}, &Impact::sequence), impacts.end()};
}

std::span<const world::WorldEvent* const> PublishEvents::after(
    const List& events, std::uint64_t cursor) const {
  if (cursor == floor) return events;
  const auto first = std::upper_bound(events.begin(), events.end(), cursor,
      [](auto sequence, const auto* event) { return sequence < event->sequence; });
  return {first, events.end()};
}

const world::WorldEvent* PublishEvents::drop_after(core::EntityId id, std::uint64_t cursor) const {
  const auto it = std::upper_bound(drops.begin(), drops.end(), std::pair{id, cursor},
      [](const auto& key, const auto* event) {
        return key < std::pair{event->entity, event->sequence};
      });
  return it != drops.end() && (*it)->entity == id ? *it : nullptr;
}

namespace {
bool pyramid_map(world::WorldRead world) {
  const auto& name = world->map().map_id();
  return name == "pyramid" || name == "br/pyramid";
}
std::uint32_t map_seed(world::WorldRead world) {
  return pyramid_map(world) ? world->map().pyramid_seed() : 1;
}
std::uint32_t rift_view_flags(const LogicalSession& state) {
  return state.rift && (state.rift_eliminated ||
      (!state.rift_revive_pending && (state.rift_revive_used || state.rift_seconds >= 600)))
      ? 8u : 0u;
}
}

std::uint16_t wire_angle(const world::WorldEntityView& entity) {
  // Player flowers stay upright; facing still drives authoritative movement
  // and aimed petals/projectiles, whose own transforms retain their rotation.
  if (entity.kind == world::EntityKind::player) {
    return 0;
  }
  if (entity.kind == world::EntityKind::npc) return 0;
  const double angle = std::atan2(entity.facing.y, entity.facing.x);
  const double turns = angle / (2.0 * std::numbers::pi);
  const double normalized = turns - std::floor(turns);
  return static_cast<std::uint16_t>(std::min(65535.0, std::floor(normalized * 65536.0)));
}

Bytes world_clock_record() {
  return wire::world_time_delta(
      region_handle,
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch())
          .count(),
      std::floor(std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch())
                     .count()));
}

void append_shop_projection(LogicalSession& state, std::vector<Bytes>& records, bool force) {
  if (state.shop_projection && (force || state.last_shop_projection != state.shop_projection)) {
    records.push_back(*state.shop_projection);
    state.last_shop_projection = state.shop_projection;
  }
}

void append_pyramid_map_command(LogicalSession& state, std::vector<Bytes>& commands, bool force) {
  if (!state.world || !pyramid_map(published_world(state))) {
    state.pyramid_map_key.reset();
    return;
  }
  // The minimap compares the key with the region's entity handle, not its seed.
  const auto key = published_world(state)->pyramid_has_map(state.account) ? region_handle : ~region_handle;
  if (force || state.pyramid_map_key != key) {
    commands.push_back(wire::pyramid_map_command(key));
    state.pyramid_map_key = key;
  }
}

void append_transfer_motion(LogicalSession& state, double seconds, std::vector<Bytes>& records) {
  auto position = state.transfer_source_position;
  if (state.transfer_source_portal && seconds > 0) {
    // Recording ticks41671337..43 settle near radius48 and -10.6 rad/s.
    // Preserve the entry point and ease its radius into that measured orbit.
    // This is a presentation trajectory, not a second authoritative body.
    const auto offset = position - *state.transfer_source_portal;
    const auto radius = 47.5 + (offset.length() - 47.5) * std::exp(-10 * seconds);
    position = *state.transfer_source_portal +
               core::rotate(core::normalized_or(offset, {1, 0}, 0), -10.6 * seconds) * radius;
  }
  records.push_back(wire::position_delta(
      {state.transfer_source_handle, static_cast<float>(position.x), static_cast<float>(position.y),
       static_cast<float>(state.transfer_source_radius), 0, "", 0}));
  for (const auto& petal : state.transfer_source_petals) {
    const auto angle = state.transfer_petal_speed * seconds;
    const auto point = position + core::rotate(petal.offset, angle);
    const auto turns = static_cast<double>(petal.angle) / 65536 + angle / (2 * std::numbers::pi);
    const auto facing = static_cast<std::uint16_t>(std::floor((turns - std::floor(turns)) * 65536));
    records.push_back(wire::position_delta({petal.handle, static_cast<float>(point.x),
                                            static_cast<float>(point.y),
                                            static_cast<float>(petal.radius), facing, "", 0}));
  }
  state.entity_x = static_cast<float>(position.x);
  state.entity_y = static_cast<float>(position.y);
  records.push_back(wire::camera_delta(view_handle, state.entity_x, state.entity_y));
}

void append_admin_channels(LogicalSession& state, std::vector<Bytes>& records, bool force) {
  if (!state.administrator || (state.admin_channels_handle && !force)) return;
  if (!state.admin_channels_handle) state.admin_channels_handle = state.allocate_handle();
  state.admin_channels_ever_sent = true;
  records.push_back(wire::admin_channels_delta(state.admin_channels_handle));
}

std::vector<Bytes> start_page_records(LogicalSession& state) {
  state.social_projection.erase(13);
  std::vector<Bytes> records{
      wire::full_transform_entity({region_handle, 0, 0, 25, 0, "", 0}),
      wire::map_region_delta(
          region_handle, wire::map_resource_kind(published_world(state)->map().map_id()),
          map_seed(published_world(state))),
      world_clock_record(),
      wire::camera_delta(view_handle, state.entity_x, state.entity_y),
      wire::view_delta(view_handle, 0, ready_view_flags),
  };
  if (state.rift) records.push_back(wire::rift_mode_delta(region_handle, true));
  append_shop_projection(state, records, true);
  append_admin_channels(state, records, true);
  return records;
}

void recycle_wire_handles(LogicalSession& state, std::span<const std::uint32_t> deleted) {
  for (const auto handle : deleted) {
    // Only dynamically allocated slots belong to this pool. A repeated or old
    // generation deletion must never release the current occupant twice.
    if (!state.allocated_handles.erase(handle)) {
      continue;
    }
    if (handle <= std::numeric_limits<std::uint32_t>::max() -
                       limits::player_handle_generation_stride) {
      state.reusable_handles.push_back(handle + limits::player_handle_generation_stride);
    }
  }
}

void clear_petal_slots(LogicalSession& state, std::vector<std::uint32_t>& deleted) {
  for (const auto& previous : state.petal_slots) {
    if (previous.handle) {
      deleted.push_back(previous.handle);
    }
  }
  state.petal_slots = {};
}

void clear_entity_cache(LogicalSession& state) {
  state.wire_handles.clear();
  state.last_entities.clear();
  state.visible_flowers.clear();
  state.guild_tag_projection.clear();
  state.last_equipment.clear();
  state.last_talents.clear();
  state.retiring_entities.clear();
  state.pyramid_map_key.reset();
  state.last_npc_interaction.clear();
  state.last_custom_assembler_recipe.reset();
  state.last_unique_cooldowns.reset();
  state.last_shop_projection.reset();
  state.last_hel_scoreboard.clear();
  state.last_rift_time_left.reset();
  state.last_split_handles.clear();
}

void clear_hel_scoreboard(LogicalSession& state, std::vector<std::uint32_t>& deleted) {
  if (state.hel_scoreboard_handle) deleted.push_back(state.hel_scoreboard_handle);
  for (const auto& [body, handle] : state.hel_score_handles) deleted.push_back(handle);
  state.hel_scoreboard_handle = 0;
  state.hel_score_handles.clear();
  state.last_hel_scoreboard.clear();
  state.last_rift_time_left.reset();
}

void collect_region_deletions(LogicalSession& state, std::vector<std::uint32_t>& deleted) {
  clear_hel_scoreboard(state, deleted);
  deleted.insert(deleted.end(), state.portal_handles.begin(), state.portal_handles.end());
  state.portal_handles.clear();
  for (const auto& [entity, handle] : state.wire_handles) {
    (void)entity;
    deleted.push_back(handle);
  }
  clear_petal_slots(state, deleted);
  clear_entity_cache(state);
}

std::uint32_t next_player_handle(std::uint32_t handle) {
  if (handle > std::numeric_limits<std::uint32_t>::max() -
                   limits::player_handle_generation_stride) {
    throw std::runtime_error("Player wire generation exhausted");
  }
  return handle + limits::player_handle_generation_stride;
}

namespace {
void append_hel_scoreboard(LogicalSession& state, std::vector<Bytes>& records,
                          std::vector<std::uint32_t>& deleted, bool force = false) {
  const auto world = published_world(state);
  if (!state.rift && world->map().map_id() != "hel") {
    clear_hel_scoreboard(state, deleted);
    return;
  }
  const auto board = state.rift && state.rift_scoreboard ? *state.rift_scoreboard
                                                       : world->hel_scoreboard();
  if (!state.hel_scoreboard_handle) state.hel_scoreboard_handle = state.allocate_handle();
  std::vector<wire::ScoreboardEntry> rows;
  rows.reserve(wire::limits::scoreboard_capacity);
  for (const auto& entry : board.leaders) {
    std::uint32_t handle = state.entity_handle;
    if (entry.account != state.account) {
      auto [alias, added] = state.hel_score_handles.try_emplace(entry.account, 0);
      if (added) alias->second = state.allocate_handle();
      handle = alias->second;
    }
    rows.push_back({handle, wire::native_score(entry.score), entry.name});
  }
  // Supply the viewer as the tenth row when outside the leaders. The native
  // fallback can also append it, but its f32 score loses integer precision.
  const auto self = world->view(state.body);
  if (self && self->alive && board.alive > board.leaders.size() &&
      std::ranges::none_of(board.leaders, [&](const auto& entry) {
        return entry.account == state.account;
      })) {
    rows.push_back({state.entity_handle, wire::native_score(self->hel_score), self->name});
  }
  // These are table identities, not extra world entities outside the AOI.
  std::erase_if(state.hel_score_handles, [&](const auto& alias) {
    if (std::ranges::any_of(board.leaders, [&](const auto& entry) {
          return entry.account == alias.first && entry.account != state.account;
        })) return false;
    deleted.push_back(alias.second);
    return true;
  });
  auto update = wire::scoreboard_delta(state.hel_scoreboard_handle, rows, board.alive);
  if (force || update != state.last_hel_scoreboard) {
    records.push_back(update);
    state.last_hel_scoreboard = std::move(update);
  }
  if (state.rift && (force || state.last_rift_time_left != state.rift_time_left)) {
    records.push_back(wire::scoreboard_timer_delta(state.hel_scoreboard_handle,
        state.rift_time_left, limits::rift_duration_seconds));
    state.last_rift_time_left = state.rift_time_left;
  }
}

wire::Equipment projected_equipment(const LogicalSession& state,
                                    const world::WorldEntityView& entity) {
  if (entity.npc_equipment) {
    wire::Equipment result{};
    for (std::size_t i = 0; i < entity.npc_equipment->size(); ++i) {
      const auto& petal = (*entity.npc_equipment)[i];
      result[i] = {world::client_petal(petal.kind),
                   static_cast<std::uint8_t>(world::client_rarity(petal.rarity))};
    }
    return result;
  }
  if (entity.owner == state.active_account()) {
    return state.equipment;
  }
  if (state.is_split()) {
    for (const auto& part : state.split_parts) {
      if (part.account == entity.owner) {
        return part.equipment;
      }
    }
  }
  wire::Equipment result{};
  if (const auto* saved = published_world(state)->loadout(entity.owner)) {
    for (std::size_t i = 0; i < result.size(); ++i) {
      result[i] = {world::client_petal((*saved)[i].kind),
                   static_cast<std::uint8_t>(world::client_rarity((*saved)[i].rarity))};
    }
  }
  return result;
}

wire::TalentBits projected_talents(const LogicalSession& state,
                                   const world::WorldEntityView& entity) {
  wire::TalentBits result{};
  for (const auto id : published_world(state)->player_talents(entity.owner)) {
    result.at(id / 8) |= static_cast<std::uint8_t>(1u << (id % 8));
  }
  // Refunded slots remain usable through the triggered Bandage's position.
  for (std::size_t slot = 5; slot < published_world(state)->talent_stats(entity.owner).slots; ++slot) {
    const auto id = slot + 2;
    result.at(id / 8) |= static_cast<std::uint8_t>(1u << (id % 8));
  }
  return result;
}

std::optional<wire::TalentStatusLabel>
projected_second_chance(const world::WorldEntityView& entity) {
  return wire::second_chance_status_label(
      entity.second_chance_active_remaining, entity.second_chance_active_duration,
      entity.second_chance_cooldown_remaining, entity.second_chance_cooldown_duration);
}

std::optional<wire::PetalStatusLabel> projected_bandage(const world::WorldEntityView& entity) {
  return wire::petal_status_label(world::client_petal(world::Petal::bandage),
                                  entity.undead_remaining, entity.undead_duration, false);
}

std::optional<wire::PetalStatusLabel> projected_unrevivable(const world::WorldEntityView& entity) {
  return wire::petal_status_label(world::client_petal(world::Petal::yggdrasil),
                                  entity.unrevivable_remaining, entity.unrevivable_duration, true);
}

struct PlayerStatusLabel {
  std::optional<wire::TalentStatusLabel> talent;
  std::optional<wire::PetalStatusLabel> petal;
  std::optional<wire::SpecialStatusLabel> special;
  bool operator==(const PlayerStatusLabel&) const = default;
};

using PlayerStatusLabels = std::array<PlayerStatusLabel, 16>;

PlayerStatusLabels projected_status_labels(const world::WorldEntityView& entity) {
  PlayerStatusLabels labels{};
  std::size_t index{};
  const auto push_talent = [&](std::optional<wire::TalentStatusLabel> status) {
    if (status && index < labels.size()) labels[index++].talent = status;
  };
  const auto push_petal = [&](std::optional<wire::PetalStatusLabel> status) {
    if (status && index < labels.size()) labels[index++].petal = status;
  };
  const auto push_special = [&](std::optional<wire::SpecialStatusLabel> status) {
    if (status && index < labels.size()) labels[index++].special = status;
  };
  const auto& bars = entity.status_bars;
  // Pyramid keeps labels compact, with Unrevivable before Second Chance.
  push_petal(projected_unrevivable(entity));
  push_talent(projected_second_chance(entity));
  push_petal(projected_bandage(entity));
  if (!entity.alive && bars.sacrifice_unrevivable) {
    push_petal(wire::petal_status_label(world::client_petal(world::Petal::sacrifice), 1, 1, true));
  }
  push_petal(wire::petal_status_label(world::client_petal(world::Petal::corruption),
                                      bars.corrupted_remaining, bars.corrupted_duration, true));
  if (entity.alive) {
    if (bars.dandelion_stacks > 0 && bars.dandelion_remaining > 0) {
      push_petal(wire::petal_status_label(
          world::client_petal(world::Petal::dandelion), bars.dandelion_remaining,
          bars.dandelion_duration, true, static_cast<std::int32_t>(bars.dandelion_stacks)));
    }
    if (bars.armor_debuff > 0 && bars.armor_debuff_remaining > 0) {
      const auto display = -std::max<std::int32_t>(
          1, static_cast<std::int32_t>(std::lround(bars.armor_debuff)));
      push_petal(wire::petal_status_label(
          world::client_petal(world::Petal::bur), bars.armor_debuff_remaining,
          bars.armor_debuff_duration, true, display));
    }
    push_special(wire::special_status_label(wire::special_status::poison,
                                            bars.poison_remaining, bars.poison_duration, true));
    if (bars.uranium_radiated) {
      push_petal(wire::petal_status_label(world::client_petal(world::Petal::uranium), 1, 1, true));
    }
    if (bars.barrel_radiated) {
      push_special(wire::special_status_label(wire::special_status::barrel_radiation, 1, 1, true));
    }
    push_special(wire::special_status_label(wire::special_status::pincer_slow,
                                            bars.slow_remaining, bars.slow_duration, true));
    if (bars.web_slowed) {
      push_special(wire::special_status_label(wire::special_status::web_slow, 1, 1, true));
    }
    push_petal(wire::petal_status_label(world::client_petal(world::Petal::shovel),
                                        bars.burrow_remaining, bars.burrow_duration, false));
    if (bars.monstera_healing) {
      push_petal(wire::petal_status_label(world::client_petal(world::Petal::monstera), 1, 1, false));
    }
    if (bars.lucky_drop_buff) {
      push_petal(wire::petal_status_label(
          world::client_petal(world::Petal::clover), 1, 1, false, 0,
          static_cast<std::uint8_t>(world::client_rarity(world::Rarity::legendary))));
    }
  }
  return labels;
}

void append_player_status_labels(wire::SparseEntity& target,
                                 const world::WorldEntityView& entity,
                                 const world::WorldEntityView* previous = nullptr) {
  if (previous &&
      previous->alive == entity.alive &&
      previous->second_chance_active_remaining == entity.second_chance_active_remaining &&
      previous->second_chance_cooldown_remaining == entity.second_chance_cooldown_remaining &&
      previous->undead_remaining == entity.undead_remaining &&
      previous->unrevivable_remaining == entity.unrevivable_remaining &&
      previous->second_chance_active_duration == entity.second_chance_active_duration &&
      previous->second_chance_cooldown_duration == entity.second_chance_cooldown_duration &&
      previous->undead_duration == entity.undead_duration &&
      previous->unrevivable_duration == entity.unrevivable_duration &&
      previous->status_bars == entity.status_bars) {
    return;
  }
  const auto labels = projected_status_labels(entity);
  const auto before = previous ? projected_status_labels(*previous) : PlayerStatusLabels{};
  bool any_changed = false;
  for (std::size_t index = 0; index < labels.size(); ++index) {
    if (labels[index] != before[index]) {
      any_changed = true;
      break;
    }
  }
  if (!any_changed) return;
  target.field(wire::protocol::entity_field::status_labels, [&](wire::Writer& writer) {
    std::uint32_t last_slot{};
    for (std::size_t index = 0; index < labels.size(); ++index) {
      if (labels[index] == before[index]) continue;
      const auto slot = static_cast<std::uint32_t>(index + 1);
      writer.varuint((slot - last_slot) ^ wire::protocol::tags::xor_mask);
      last_slot = slot;
      const auto& item = labels[index];
      if (item.talent) {
        writer.u8(1).varuint(2).varuint(item.talent->talent)
            .u8(item.talent->progress).varuint(0);
      } else if (item.special) {
        writer.u8(1).varuint(3).varuint(item.special->kind)
            .u8(item.special->progress)
            .varuint(wire::zigzag_encode(item.special->number));
      } else if (item.petal) {
        writer.u8(1).varuint(0).varuint(item.petal->type)
            .u8(item.petal->rarity).u8(item.petal->progress)
            .varuint(wire::zigzag_encode(item.petal->number));
      } else {
        writer.u8(0);
      }
    }
    writer.varuint(wire::protocol::tags::end);
  });
}

void write_equipment_fields(wire::SparseEntity& target, const wire::Equipment& equipment,
                            std::optional<std::uint8_t> selected = std::nullopt) {
  if (selected && *selected >= wire::limits::maximum_loadout_slots) {
    throw std::runtime_error("Invalid equipment handle or loadout index");
  }
  target.field(wire::protocol::entity_field::equipment, [&](wire::Writer& writer) {
    for (const auto& item : equipment) {
      if (item.type > wire::limits::maximum_item_type ||
          item.rarity > wire::limits::maximum_rarity) {
        throw std::runtime_error("Invalid equipment descriptor");
      }
      writer.varuint(1u ^ wire::protocol::tags::xor_mask).varuint(item.type);
      if (item.type) writer.u8(item.rarity);
    }
    writer.varuint(wire::protocol::tags::end);
  });
  if (selected) target.u8(wire::protocol::entity_field::selected_loadout, *selected);
}

void write_player_score_field(wire::SparseEntity& target, std::uint64_t score) {
  constexpr std::uint32_t maximum_float_score = 0xffffff00u;
  target.f32(wire::protocol::entity_field::player_score,
             static_cast<float>(std::min<std::uint64_t>(score, maximum_float_score)));
}

constexpr std::uint8_t flower_layer = 16;
constexpr std::uint8_t petal_layer = 15;
std::uint8_t mob_render_layer(world::Mob kind) {
  switch (kind) {
    case world::Mob::ant_hole:
      return 4;
    case world::Mob::garbage:
    case world::Mob::rock:
    case world::Mob::dandelion:
      return 9;
    default:
      return 12;
  }
}

std::vector<Bytes> world_region_records(LogicalSession& state) {
  std::vector<Bytes> records{
      wire::full_transform_entity({region_handle, 0, 0, 25, 0, "", 0}),
      wire::map_region_delta(region_handle, wire::map_resource_kind(published_world(state)->map().map_id()),
                             map_seed(published_world(state))),
      world_clock_record(),
  };
  if (state.rift) records.push_back(wire::rift_mode_delta(region_handle, true));
  append_shop_projection(state, records, true);
  append_admin_channels(state, records, true);
  return records;
}

void append_map_portals(LogicalSession& state, std::vector<Bytes>& records) {
  if (!state.portal_handles.empty()) {
    return;
  }
  for (const auto& warp : published_world(state)->map().warps()) {
    if (warp.kind != world::MapWarp::Kind::portal || warp.map.empty()) {
      continue;
    }
    try {
      (void)wire::map_resource_kind(warp.map);
    } catch (const std::invalid_argument&) {
      continue;  // Only the enabled static destinations have a working route.
    }
    const auto handle = state.allocate_handle();
    state.portal_handles.push_back(handle);
    // Recording seq331: radius100, layer7, white, parent=map region.
    records.push_back(
        wire::full_transform_entity({handle, static_cast<float>(warp.position.x),
                                     static_cast<float>(warp.position.y), 100, 0, "", 0},
                                    region_handle));
    records.push_back(wire::entity_style_delta(handle, "", 7));
    records.push_back(wire::portal_appearance_delta(handle));
  }
}

std::uint32_t handle_for(LogicalSession& state, const world::WorldEntityView& entity) {
  const auto id = entity.id;
  if (id == state.body) {
    state.wire_handles[id] = state.entity_handle;
    return state.entity_handle;
  }
  const auto found = state.wire_handles.find(id);
  if (found != state.wire_handles.end()) {
    return found->second;
  }
  const auto handle = state.allocate_handle(
      entity.kind == world::EntityKind::petal && entity.petal == world::Petal::card
          ? std::optional{entity.card_suit} : std::nullopt,
      entity.kind == world::EntityKind::petal && entity.petal == world::Petal::domino
          ? entity.domino_tile : std::nullopt);
  state.wire_handles.emplace(id, handle);
  return handle;
}

// References may point outside the observer's current visibility set.
std::uint32_t visible_handle(const LogicalSession& state, core::EntityId id) {
  const auto found = state.wire_handles.find(id);
  return found == state.wire_handles.end() ? 0 : found->second;
}

void append_petal_slots(LogicalSession& state, std::vector<Bytes>& records) {
  constexpr auto full_health = std::numeric_limits<std::uint8_t>::max();
  constexpr auto ready = std::numeric_limits<std::uint16_t>::max();
  const auto slots = published_world(state)->petal_slot_status(state.life);
  const auto count = published_world(state)->talent_stats(state.active_account()).slots;
  wire::SparseEntity slot_delta(1);
  for (std::size_t slot = 0; slot < std::min(count, slots.size()); ++slot) {
    // Recorded exhausted charge petals send zero alongside their recharge.
    // Preserve a positive byte for a living petal whose tiny HP floors to zero:
    // the original renderer treats a zero health byte as the default full mask.
    const auto health =
        slots[slot].health_fraction <= 0
            ? std::uint8_t{0}
            : static_cast<std::uint8_t>(
                  std::clamp(std::floor(slots[slot].health_fraction * full_health), 1.0, 255.0));
    // Quantize recharge to 256 visual steps (0.39% per step) while guaranteeing
    // strict (0 < p < 1) -> (0 < recharge < 65535), cutting redundant slot deltas
    // for slow-reloading petals without visible change on the 40px icon bar.
    const auto progress = std::clamp(slots[slot].recharge_progress, 0.0, 1.0);
    const auto recharge =
        progress <= 0.0   ? std::uint16_t{0}
        : progress >= 1.0 ? ready
                          : static_cast<std::uint16_t>(
                                std::clamp(std::ceil(progress * 255.0), 1.0, 254.0) * 257.0);
    const auto counter = slots[slot].counter;
    auto& previous = state.petal_slots[slot];
    const auto disabled = slots[slot].disabled;
    const auto locked = slots[slot].locked;
    wire::SlotPetals petals{};
    for (std::size_t copy = 0; copy < petals.size(); ++copy) {
      const auto id = slots[slot].petals[copy];
      if (id.valid()) {
        petals[copy] = visible_handle(state, id);
      }
    }
    if (!previous.handle && health == full_health && recharge == ready && !counter && !disabled &&
        !locked &&
        petals == previous.petals) {
      continue;
    }
    const bool created = !previous.handle;
    const bool state_changed = created || previous.health != health ||
                               previous.recharge != recharge || previous.disabled != disabled ||
                               previous.locked != locked;
    const bool counter_changed = previous.counter != counter;
    const bool petals_changed = previous.petals != petals;
    if (!state_changed && !counter_changed && !petals_changed) {
      continue;
    }
    if (created) {
      previous.handle = state.allocate_handle();
    }
    slot_delta.reset(previous.handle);
    if (created) {
      slot_delta.u8(wire::protocol::entity_field::slot_index, static_cast<std::uint8_t>(slot));
    }
    if (created || previous.health != health) {
      slot_delta.u8(wire::protocol::entity_field::slot_health, health);
      previous.health = health;
    }
    if (created || previous.recharge != recharge) {
      slot_delta.varuint(wire::protocol::entity_field::slot_recharge, recharge);
      previous.recharge = recharge;
    }
    if (created || previous.disabled != disabled || previous.locked != locked) {
      slot_delta.u8(wire::protocol::entity_field::slot_flags,
                    static_cast<std::uint8_t>((locked ? 1 : 0) | (disabled ? 2 : 0)));
      previous.disabled = disabled;
      previous.locked = locked;
    }
    if (counter_changed) {
      if (counter == std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("Invalid petal slot counter projection");
      }
      slot_delta.varuint(wire::protocol::entity_field::slot_counter, counter ? *counter + 1 : 0);
      previous.counter = counter;
    }
    if (petals_changed) {
      slot_delta.field(wire::protocol::entity_field::slot_petals, [&](wire::Writer& writer) {
        std::uint32_t last{};
        for (std::uint32_t i = 0; i < petals.size(); ++i) {
          if (petals[i] == previous.petals[i]) continue;
          writer.varuint((i + 1 - last) ^ wire::protocol::tags::xor_mask).u32(petals[i]);
          last = i + 1;
        }
        writer.varuint(wire::protocol::tags::end);
      });
      previous.petals = petals;
    }
    records.push_back(slot_delta.finish());
  }
}

void append_npc_interaction(LogicalSession& state, std::vector<Bytes>& records,
                            std::vector<Bytes>& commands, bool force) {
  const auto flower = state.last_entities.find(state.body);
  if (flower == state.last_entities.end()) return;
  std::uint16_t flags = flower->second.effect_flags;
  std::optional<wire::AssemblerOffer> offer;
  std::shared_ptr<const core::CustomAssemblerRecipe> custom_recipe;
  if (state.playing &&
      state.transfer_animation == LogicalSession::TransferAnimation::none) {
    if (const auto npc = published_world(state)->nearby_npc(state.active_account())) {
      switch (npc->map_object) {
        case world::MapObjectKind::trader: flags |= wire::npc_interaction::trader; break;
        case world::MapObjectKind::oracle: flags |= wire::npc_interaction::oracle; break;
        case world::MapObjectKind::titan: flags |= wire::npc_interaction::titan; break;
        case world::MapObjectKind::crystal: flags |= wire::npc_interaction::crystal; break;
        case world::MapObjectKind::assembler:
          if (npc->custom_assembler_recipe) {
            custom_recipe = npc->custom_assembler_recipe;
            offer = wire::AssemblerOffer{
                static_cast<std::uint8_t>(wire::limits::custom_assembler_recipe),
                static_cast<std::uint8_t>(world::client_rarity(npc->rarity))};
          } else {
            offer = wire::AssemblerOffer{static_cast<std::uint8_t>(npc->assembler_recipe),
                                        static_cast<std::uint8_t>(world::client_rarity(npc->rarity))};
          }
          break;
        default: break;
      }
    }
  }
  if (custom_recipe &&
      (force || !state.last_custom_assembler_recipe ||
       *state.last_custom_assembler_recipe != *custom_recipe)) {
    commands.push_back(wire::custom_assembler_recipe_command(*custom_recipe));
    state.last_custom_assembler_recipe = custom_recipe;
  }
  auto update = wire::npc_interaction_delta(state.entity_handle, flags, offer);
  if (force || update != state.last_npc_interaction) {
    records.push_back(update);
    state.last_npc_interaction = std::move(update);
  }
  if (state.unique_cooldowns &&
      (force || state.last_unique_cooldowns != state.unique_cooldowns)) {
    records.push_back(*state.unique_cooldowns);
    state.last_unique_cooldowns = state.unique_cooldowns;
  }
}

Bytes death_source_record(const LogicalSession& state) {
  const auto* player = published_world(state)->profile(state.body);
  if (player && player->poison_death) {
    return wire::death_source_delta(view_handle, 0, 0, true);
  }
  if (player && player->killer_mob) {
    const auto [mob, rarity] = *player->killer_mob;
    return wire::death_source_delta(view_handle, world::client_mob(mob),
                                    world::client_rarity(rarity));
  }
  return wire::death_source_delta(view_handle);
}

bool all_split_parts_dead(const LogicalSession& state) {
  if (!state.is_split()) return true;
  const auto world = published_world(state);
  for (const auto& part : state.split_parts) {
    const auto* rec = world->players().find_account(part.account);
    if (rec && rec->phase == sim::PlayerPhase::alive) {
      return false;
    }
  }
  return true;
}

std::vector<std::uint32_t> collect_split_handles(const LogicalSession& state) {
  std::vector<std::uint32_t> handles;
  if (!state.is_split()) return handles;
  handles.reserve(state.split_parts.size() > 1 ? state.split_parts.size() - 1 : 0);
  const auto world = published_world(state);
  // Native client.wasm (f2242, f1558, f1247, f581) already processes view_follow
  // (the currently controlled flower) separately and iterates view field 48 for
  // the OTHER split bodies only; including view_follow duplicates self in the
  // left-side HUD with a zero-length spinning arrow.
  for (std::size_t idx = 0; idx < state.split_parts.size(); ++idx) {
    if (idx == state.active_split_part) continue;
    const auto& part = state.split_parts[idx];
    const auto* rec = world->players().find_account(part.account);
    const auto body = rec && rec->body.valid() ? rec->body : part.body;
    if (const auto handle = visible_handle(state, body);
        handle && handle != state.entity_handle) {
      handles.push_back(handle);
    }
  }
  return handles;
}

std::uint8_t projected_health_flags(const world::WorldEntityView& entity) {
  if (entity.kind == world::EntityKind::player) {
    return entity.alive ? 3 : 2;
  }
  if (entity.kind != world::EntityKind::mob && entity.kind != world::EntityKind::npc) {
    return 0;
  }
  // Ocean-2 seq6524: head flags2, bodies flags4. Native mask2 enables bars/labels.
  return entity.mob == world::Mob::leech_body ? 4 : 2;
}

wire::BasicEntity project_transform(std::uint32_t handle, const world::WorldEntityView& entity) {
  // Attached native Dandelion seeds / Wasp missiles use field44 and local coordinates.
  const auto position = entity.projectile_attached ? entity.projectile_offset : entity.position;
  return {handle,
          static_cast<float>(position.x),
          static_cast<float>(position.y),
          static_cast<float>(entity.radius),
          wire_angle(entity),
          entity.name,
          0};
}

std::uint8_t render_layer(const world::WorldEntityView& entity) {
  if (entity.native_web) {
    return 2;
  }
  if (entity.native_projectile_type) {
    if (entity.native_projectile_type == 10) return 7;
    return entity.native_projectile_type == 5 || entity.native_projectile_type == 8 ? 11 : 14;
  }
  using Kind = world::EntityKind;
  switch (entity.kind) {
    case Kind::player:
      return entity.alive ? flower_layer : 6;
    case Kind::petal:
      return petal_layer;
    case Kind::mob:
      return mob_render_layer(entity.mob);
    case Kind::npc:
      return entity.map_object == world::MapObjectKind::crystal ? 9 : 12;
    case Kind::drop:
      return 10;
    case Kind::projectile:
      return 14;
  }
  return 0;
}

std::uint8_t render_flags(const world::WorldEntityView& entity) {
  if (entity.native_web) {
    return 8;
  }
  // Pyramid HP0 Tombs use bit 0 to open the lid and bit 2 to delay the native fade.
  return entity.kind == world::EntityKind::mob && entity.mob == world::Mob::tomb &&
                 entity.health <= 0
             ? 5
             : 0;
}

void write_projectile_appearance(wire::SparseEntity& target, const LogicalSession& state,
                                 const world::WorldEntityView& entity) {
  const auto source = visible_handle(state, entity.projectile_source);
  if (entity.native_web) {
    const auto type = static_cast<std::uint8_t>(
        (entity.petal == world::Petal::electric_web ? 2 : 0) | (entity.owner_life.valid() ? 1 : 0));
    target.u8(wire::protocol::entity_field::web_flags, type)
        .u32(wire::protocol::entity_field::petal_owner, source)
        .u32(wire::protocol::entity_field::attached_source, 0);
    return;
  }
  const auto type = entity.native_projectile_type;
  if ((type != 1 && type != 2 && type != 3 && type != 13 && (type < 5 || type > 11)) ||
      (entity.projectile_attached && !source)) {
    throw std::runtime_error("Invalid mob projectile appearance");
  }
  target.u8(wire::protocol::entity_field::projectile_flags, 0)
      .varuint(wire::protocol::entity_field::projectile_type, type)
      .u32(wire::protocol::entity_field::petal_owner, source)
      .u32(wire::protocol::entity_field::attached_source, entity.projectile_attached ? source : 0);
}

void write_petal_owner(wire::SparseEntity& target, const LogicalSession& state,
                       const world::WorldEntityView& entity) {
  if (target.has_field(wire::protocol::entity_field::petal_owner)) return;
  auto source = entity.projectile_source;
  if (entity.owner_life.valid()) {
    if (const auto* owner = published_world(state)->players().find_life(entity.owner_life)) {
      source = owner->body;
    }
  }
  if (source.valid()) {
    if (const auto parent = visible_handle(state, source)) {
      target.u32(wire::protocol::entity_field::petal_owner, parent);
    }
  }
}

std::vector<Bytes> world_entity_records(LogicalSession& state, const world::WorldEntityView& entity,
                                        bool appearance = true) {
  const auto handle = handle_for(state, entity);
  // Simulation positions are absolute for every kind, including orbiting petals.
  const auto projected = project_transform(handle, entity);
  // The native Web renderer uses the arrival bit to unfold a newly placed net.
  const auto arriving = entity.kind == world::EntityKind::drop || entity.native_web;
  std::vector<Bytes> records;
  records.reserve(appearance ? 3 : 1);
  records.push_back(wire::full_transform_entity(projected, region_handle, arriving));
  if (appearance) {
    using Kind = world::EntityKind;
    namespace ef = wire::protocol::entity_field;
    const auto layer = render_layer(entity);
    const auto rflags = render_flags(entity);
    wire::SparseEntity sparse(handle);
    bool add_marker_component = false;

    sparse.u8(ef::render_layer, layer).u8(ef::render_flags, rflags);
    // Mob and NPC descriptors supply their native localized labels.
    // Installing component 15 (name) on flower-shaped mobs/NPCs that
    // also carry player state triggers the Alt player pointer chevron.
    if (entity.kind != Kind::mob && entity.kind != Kind::npc) {
      if (entity.name.size() > wire::limits::maximum_entity_name_bytes) {
        throw std::runtime_error("Invalid entity style projection");
      }
      sparse.cstring(ef::name, entity.name).cstring(ef::name_metadata, "");
    }

    if (entity.native_web || entity.native_projectile_type) {
      write_projectile_appearance(sparse, state, entity);
    } else if (entity.kind == Kind::petal || entity.kind == Kind::projectile) {
      const auto ptype = world::client_petal(entity.petal);
      const auto prarity = static_cast<std::uint8_t>(world::client_rarity(entity.rarity));
      if (ptype == 0 || ptype > wire::limits::maximum_item_type ||
          prarity > wire::limits::maximum_rarity) {
        throw std::runtime_error("Invalid petal appearance projection");
      }
      sparse.u8(ef::petal_flags, entity.petal_flags)
          .field(ef::petal_descriptor, [ptype, prarity](wire::Writer& writer) {
            writer.varuint(ptype).u8(prarity);
          });
      write_petal_owner(sparse, state, entity);
    } else if (entity.kind == Kind::mob || entity.kind == Kind::npc) {
      const auto type = entity.map_object != world::MapObjectKind::none
                            ? world::client_map_object(entity.map_object)
                            : world::client_mob(entity.mob);
      const auto mrarity = static_cast<std::uint8_t>(world::client_rarity(entity.rarity));
      if (type == 0 || type > wire::limits::maximum_mob_type ||
          mrarity > wire::limits::maximum_rarity ||
          entity.mob_flags > wire::limits::maximum_entity_flags) {
        throw std::runtime_error("Invalid mob appearance projection");
      }
      if ((type == 63 || type == 66 || type == 70 || type == 83) && !entity.npc_equipment) {
        sparse.varuint(ef::flower_flags, type == 70 ? 1u : 0u);
      }
      sparse.u8(ef::mob_flags, entity.mob_flags)
          .field(ef::mob_descriptor, [type, mrarity](wire::Writer& writer) {
            writer.varuint(type).u8(mrarity);
          });
      if (type != 35) {
        sparse.u8(ef::mob_state, entity.mob_state);
      }
      if (type == 57) {
        add_marker_component = true;
      }
      if (entity.kind == Kind::mob && world::has_shooter_specials(entity.mob)) {
        write_petal_owner(sparse, state, entity);
      }
      if (entity.projectile_attached) {
        const auto attached = visible_handle(state, entity.projectile_source);
        if (handle == attached) throw std::runtime_error("Invalid entity attachment");
        sparse.u32(ef::attached_source, attached);
      }
      if (entity.segmented) {
        const auto leader = visible_handle(state, entity.segment_leader);
        if (handle == leader) throw std::runtime_error("Invalid segment leader projection");
        sparse.u32(ef::segment_leader, leader);
      }
    } else if (entity.kind == Kind::drop) {
      if (entity.map_pickup) {
        sparse.field(ef::loot_descriptor, [](wire::Writer& writer) { writer.varuint(1).varuint(0); });
      } else {
        const auto ptype = world::client_petal(entity.petal);
        const auto prarity = static_cast<std::uint8_t>(world::client_rarity(entity.rarity));
        if (ptype == 0 || ptype > wire::limits::maximum_item_type ||
            prarity > wire::limits::maximum_rarity) {
          throw std::runtime_error("Invalid drop appearance projection");
        }
        sparse.field(ef::loot_descriptor, [ptype, prarity](wire::Writer& writer) {
          writer.varuint(0).varuint(ptype).u8(prarity);
        });
      }
      if (!entity.drop_count) throw std::runtime_error("Invalid drop state projection");
      sparse.varuint(ef::loot_count, entity.drop_count).u8(ef::loot_flags, 0);
    }

    sparse.u8(ef::health, wire::quantized_health(entity.health, entity.max_health))
        .u8(ef::shield, wire::quantized_shield(entity.shield, entity.max_health))
        .u8(ef::health_flags, projected_health_flags(entity));
    if (entity.effect_flags && entity.id != state.body) {
      if (entity.effect_flags > wire::limits::maximum_entity_effect_flags) {
        throw std::runtime_error("Invalid entity effect flags");
      }
      sparse.u16(ef::effect_flags, entity.effect_flags);
    }

    if (entity.kind == Kind::player) {
      if (state.rift || published_world(state)->map().map_id() == "hel") {
        write_player_score_field(sparse, entity.hel_score);
      }
      sparse.u8(ef::mana, wire::quantized_mana(entity.mana, entity.max_mana));
      if (!std::isfinite(entity.orbit_speed)) {
        throw std::runtime_error("Invalid player orbit speed projection");
      }
      sparse.f32(ef::orbit_speed, entity.orbit_speed);
      if (!std::isfinite(entity.petal_reload_multiplier) || entity.petal_reload_multiplier < 0) {
        throw std::runtime_error("Invalid player reload multiplier projection");
      }
      sparse.f32(ef::petal_reload_multiplier, entity.petal_reload_multiplier);
      if (!std::isfinite(entity.petal_health_bonus) || entity.petal_health_bonus < 0) {
        throw std::runtime_error("Invalid player petal health bonus projection");
      }
      if (entity.petal_health_bonus > 0) {
        sparse.f32(ef::petal_health_bonus, entity.petal_health_bonus);
      }
      if (!entity.level) throw std::runtime_error("Invalid player level projection");
      sparse.varuint(ef::player_level, entity.level);
      const auto prarity = world::client_rarity(entity.rarity);
      if (prarity > wire::limits::maximum_rarity) {
        throw std::runtime_error("Invalid player rarity projection");
      }
      sparse.varuint(ef::player_rarity, prarity);
      append_player_status_labels(sparse, entity);
      sparse.varuint(ef::flower_flags,
                     wire::quantized_flower_flags(entity.attack, entity.defend,
                                                  entity.appearance_flags))
          .u8(ef::gaze, wire::quantized_gaze(entity.facing));
      if (entity.flower_skin) {
        sparse.u8(7U, entity.flower_skin);
      }
      const auto talents = projected_talents(state, entity);
      sparse.bytes(ef::talents, talents);
      state.last_talents[entity.id] = talents;
      const auto equipment = projected_equipment(state, entity);
      write_equipment_fields(
          sparse, equipment,
          entity.owner == state.active_account() ? std::optional{state.selected_loadout}
                                                 : std::nullopt);
      state.last_equipment[entity.id] = equipment;
    } else if (entity.npc_equipment) {
      if (!std::isfinite(entity.orbit_speed)) {
        throw std::runtime_error("Invalid player orbit speed projection");
      }
      sparse.f32(ef::orbit_speed, entity.orbit_speed)
          .varuint(ef::flower_flags,
                   wire::quantized_flower_flags(entity.attack, entity.defend,
                                                entity.appearance_flags))
          .u8(ef::gaze, wire::quantized_gaze(entity.facing));
      const auto equipment = projected_equipment(state, entity);
      write_equipment_fields(sparse, equipment);
      state.last_equipment[entity.id] = equipment;
    }

    if (add_marker_component) {
      constexpr std::array components{wire::protocol::entity_component::marker};
      records.push_back(sparse.finish(components));
    } else {
      records.push_back(sparse.finish());
    }
    if (entity.id == state.body && !entity.alive && all_split_parts_dead(state)) {
      records.push_back(death_source_record(state));
    }
  }
  state.last_entities[entity.id] = entity;
  return records;
}

bool always_visible_other_petal(world::Petal kind) {
  switch (kind) {
    case world::Petal::bulb:
    case world::Petal::mark:
    case world::Petal::yggdrasil:
    case world::Petal::moon:
    case world::Petal::wax:
    case world::Petal::monstera:
    case world::Petal::honey:
    case world::Petal::web:
    case world::Petal::electric_web:
    case world::Petal::ankh:
      return true;
    default:
      return false;
  }
}

bool hidden_other_petal(const LogicalSession& state, const world::WorldEntityView& entity) {
  return state.hide_other_petals && entity.owner.valid() && !state.owns_account(entity.owner) &&
         (entity.kind == world::EntityKind::petal || entity.kind == world::EntityKind::projectile) &&
         !always_visible_other_petal(entity.petal);
}

struct ProjectedInterestEntity {
  const world::WorldEntityView* entity{};
  bool minimap_only{};
};

std::vector<ProjectedInterestEntity> world_interest_entities(const LogicalSession& state,
                                                             core::Vec2 center,
                                                             PhaseDurations& phases,
                                                             PublishViews& views) {
  PhaseTimer timer{phases.aoi};
  auto full_ids =
      published_world(state)->observer_interest(state.account, center, world_interest_extents(state));
  const auto interest_count = full_ids.size();
  const auto world = published_world(state);
  // Always keep sibling split flowers in the projected view so view field48 handles stay valid.
  if (state.is_split()) {
    for (const auto& part : state.split_parts) {
      const auto* player = world->players().find_account(part.account);
      if (player && player->body.valid()) {
        full_ids.push_back(player->body);
      }
    }
  }
  // Squad mates (and their split siblings) always keep full real-time deltas for HUD health/status.
  for (const auto account : state.squad_accounts) {
    if (const auto* player = world->players().find_account(account);
        player && player->body.valid()) {
      full_ids.push_back(player->body);
    }
    for (std::uint8_t part = 1; part <= 2; ++part) {
      if (const auto* sibling =
              world->players().find_account(world::split_part_account(account, part));
          sibling && sibling->body.valid()) {
        full_ids.push_back(sibling->body);
      }
    }
  }
  if (full_ids.size() != interest_count) {
    std::sort(full_ids.begin() + interest_count, full_ids.end());
    std::inplace_merge(full_ids.begin(), full_ids.begin() + interest_count, full_ids.end());
    full_ids.erase(std::unique(full_ids.begin(), full_ids.end()), full_ids.end());
  }

  // Off-screen guildmates beyond AOI are only needed for cyan minimap dots; mark them
  // minimap_only so combat deltas (face/HP/mana/equipment/status) are suppressed until visible.
  std::vector<core::EntityId> minimap_ids;
  minimap_ids.reserve(state.guild_accounts.size());
  for (const auto account : state.guild_accounts) {
    if (const auto* player = world->players().find_account(account);
        player && player->body.valid() &&
        !std::binary_search(full_ids.begin(), full_ids.end(), player->body)) {
      minimap_ids.push_back(player->body);
    }
    for (std::uint8_t part = 1; part <= 2; ++part) {
      if (const auto* sibling =
              world->players().find_account(world::split_part_account(account, part));
          sibling && sibling->body.valid() &&
          !std::binary_search(full_ids.begin(), full_ids.end(), sibling->body)) {
        minimap_ids.push_back(sibling->body);
      }
    }
  }
  if (!minimap_ids.empty()) {
    std::sort(minimap_ids.begin(), minimap_ids.end());
    minimap_ids.erase(std::unique(minimap_ids.begin(), minimap_ids.end()), minimap_ids.end());
  }

  std::optional<world::Rarity> observer_goggles;
  if (state.body.valid()) {
    if (const auto* self_view = views.find(state.body); self_view && self_view->alive) {
      observer_goggles = self_view->goggles_rarity;
    }
  }
  const auto hidden_ghost = [&](const world::WorldEntityView& entity) {
    if (entity.kind == world::EntityKind::mob && entity.invisible) {
      return !observer_goggles || *observer_goggles < entity.rarity;
    }
    if (entity.projectile_source.valid()) {
      if (const auto* source = views.find(entity.projectile_source);
          source && source->kind == world::EntityKind::mob && source->invisible) {
        return !observer_goggles || *observer_goggles < source->rarity;
      }
    }
    return false;
  };
  std::vector<ProjectedInterestEntity> entities;
  entities.reserve(full_ids.size() + minimap_ids.size());
  const auto try_push = [&](core::EntityId id, bool minimap_only) {
    const auto* entity = views.find(id);
    if (!entity) return;
    if (hidden_other_petal(state, *entity) || hidden_ghost(*entity)) return;
    if (entity->kind == world::EntityKind::drop && entity->owner.valid() &&
        entity->owner != state.account) {
      return;
    }
    if (entity->kind == world::EntityKind::drop &&
        state.ui_preferences.hide_low_rarity_drops &&
        entity->rarity < world::Rarity::legendary) {
      return;
    }
    entities.push_back({entity, minimap_only});
  };
  std::size_t fi = 0;
  std::size_t mi = 0;
  while (fi < full_ids.size() && mi < minimap_ids.size()) {
    if (full_ids[fi] < minimap_ids[mi]) {
      try_push(full_ids[fi++], false);
    } else {
      try_push(minimap_ids[mi++], true);
    }
  }
  while (fi < full_ids.size()) try_push(full_ids[fi++], false);
  while (mi < minimap_ids.size()) try_push(minimap_ids[mi++], true);
  return entities;
}
}  // namespace
std::vector<Bytes> world_baseline_records(LogicalSession& state, PhaseDurations& phases,
                                          bool include_region, PublishViews& views,
                                          std::vector<Bytes>& commands) {
  state.visible_flowers.clear();
  state.guild_tag_projection.clear();
  std::vector<Bytes> records;
  if (include_region) {
    state.social_projection.erase(13);  // Invitation fields live on the recreated view.
    records = world_region_records(state);
  } else {
    records.push_back(wire::map_region_delta(
        region_handle, wire::map_resource_kind(published_world(state)->map().map_id()), map_seed(published_world(state))));
    if (state.rift) records.push_back(wire::rift_mode_delta(region_handle, true));
  }
  state.map_revision = published_world(state)->map_revision();
  state.map_changing = published_world(state)->pyramid_changing();
  if (pyramid_map(published_world(state))) {
    records.push_back(wire::map_changing_delta(region_handle, state.map_changing));
  }
  const auto world = published_world(state);
  const auto* player = world->players().find_life(state.life);
  if (player == nullptr || !player->body.valid()) {
    return records;
  }
  append_map_portals(state, records);
  const auto* player_body = player->body.valid() ? world->bodies().find(player->body) : nullptr;
  const auto player_position = player_body != nullptr ? player_body->position : world->spawn_point();
  const auto center = world_interest_center(state, player_position);
  const auto entities = world_interest_entities(state, center, phases, views);
  // Allocate only entities actually selected for this view, before resolving
  // owner/source links. Reused lower slots can precede their spawning mob.
  for (const auto& entry : entities) {
    const auto* entity = entry.entity;
    const auto handle = handle_for(state, *entity);
    if (entity->kind == world::EntityKind::player && !entry.minimap_only) {
      state.visible_flowers.push_back({entity->owner, handle});
    }
  }
  for (const auto& entry : entities) {
    auto entity_records = world_entity_records(state, *entry.entity);
    records.insert(records.end(), std::make_move_iterator(entity_records.begin()),
                   std::make_move_iterator(entity_records.end()));
  }
  append_petal_slots(state, records);
  append_npc_interaction(state, records, commands, true);
  append_hel_scoreboard(state, records, state.pending_deletions, true);
  if (const auto* body = world->bodies().find(player->body)) {
    state.entity_x = static_cast<float>(body->position.x);
    state.entity_y = static_cast<float>(body->position.y);
    records.push_back(wire::camera_delta(32770, state.entity_x, state.entity_y));
    state.view_zoom = static_cast<float>(1 / (1 + world->player_stats(state.life).vision_delta));
    state.view_flags = rift_view_flags(state);
    records.push_back(wire::view_delta(32770, state.entity_handle, state.view_flags, state.view_zoom));
    auto split_handles = collect_split_handles(state);
    if (!split_handles.empty()) {
      records.push_back(wire::view_split_entities_delta(view_handle, split_handles));
    }
    state.last_split_handles = std::move(split_handles);
    state.follow_pending = false;
    state.camera_glide_steps = 0;
    state.world_baseline = true;
  }
  return records;
}

std::vector<Bytes> world_delta_records(LogicalSession& state, PhaseDurations& phases,
                                       PublishViews& views, std::vector<Bytes>& commands) {
  const auto world = published_world(state);
  std::vector<Bytes> records;
  std::vector<std::uint32_t> deleted;
  if (state.map_revision != world->map_revision()) {
    records.push_back(wire::map_region_delta(
        region_handle, wire::map_resource_kind(world->map().map_id()), map_seed(world)));
    state.map_revision = world->map_revision();
  }
  if (state.map_changing != world->pyramid_changing()) {
    state.map_changing = world->pyramid_changing();
    records.push_back(wire::map_changing_delta(region_handle, state.map_changing));
  }
  const auto* player = world->players().find_life(state.life);
  const auto* player_body =
      player != nullptr && player->body.valid() ? world->bodies().find(player->body) : nullptr;
  const auto player_position =
      player_body != nullptr ? player_body->position : world->spawn_point();
  const auto interest_center = world_interest_center(state, player_position);
  const auto entities = world_interest_entities(state, interest_center, phases, views);
  records.reserve(entities.size() + 4);
  // Allocate handles for the entire view before emitting references between
  // entities. The interest query supplies unique entities in identity order.
  struct Projection {
    std::uint32_t handle;
    world::WorldEntityView* last;
  };
  std::vector<Projection> projections;
  projections.reserve(entities.size());
  std::vector<core::EntityId> newly_visible;
  auto previous_entity = state.last_entities.begin();
  auto wire_handle = state.wire_handles.begin();
  state.visible_flowers.clear();
  for (const auto& entry : entities) {
    const auto* entity = entry.entity;
    const auto id = entity->id;
    while (previous_entity != state.last_entities.end() && previous_entity->first < id) {
      ++previous_entity;
    }
    while (wire_handle != state.wire_handles.end() && wire_handle->first < id) {
      ++wire_handle;
    }
    const bool known = previous_entity != state.last_entities.end() && previous_entity->first == id;
    auto* last = known ? &previous_entity->second : nullptr;
    if (last && last->kind == world::EntityKind::mob && entity->kind == world::EntityKind::mob &&
        last->mob != entity->mob) {
      // Recreate the wire handle when a mob transforms (e.g. Beetle <-> Hel Beetle)
      // so client.wasm installs the new mob renderer cleanly on the same frame.
      if (wire_handle != state.wire_handles.end() && wire_handle->first == id) {
        deleted.push_back(wire_handle->second);
        wire_handle = state.wire_handles.erase(wire_handle);
      }
      previous_entity = state.last_entities.erase(previous_entity);
      state.retiring_entities.erase(id);
      last = nullptr;
    }
    if (!last) {
      newly_visible.push_back(id);
    }
    const bool reuse =
        wire_handle != state.wire_handles.end() && wire_handle->first == id && id != state.body;
    const auto handle = reuse ? wire_handle->second : handle_for(state, *entity);
    if (entity->kind == world::EntityKind::player && !entry.minimap_only) {
      state.visible_flowers.push_back({entity->owner, handle});
    }
    projections.push_back({handle, last});
  }
  const auto entered_view = [&](core::EntityId id) {
    return std::binary_search(newly_visible.begin(), newly_visible.end(), id);
  };
  namespace ef = wire::protocol::entity_field;
  const double vision = 1.0 + world->player_stats(state.life).vision_delta;
  const double camera_zoom =
      std::clamp(player ? player->camera_zoom : 1.0, 1.0, std::max(1.0, 1.2 * vision));
  const core::Vec2 visible_half{1040.0 * vision / camera_zoom, 590.0 * vision / camera_zoom};
  const bool crowded_aoi = entities.size() > 120;
  const bool very_crowded_aoi = entities.size() > 240;
  const bool extreme_crowded_aoi = entities.size() > 400;
  wire::SparseEntity delta(1);
  for (std::size_t i = 0; i < entities.size(); ++i) {
    const auto& entity = *entities[i].entity;
    const bool minimap_only = entities[i].minimap_only;
    const auto [handle, last] = projections[i];
    if (!last) {
      auto added = world_entity_records(state, entity);
      records.insert(records.end(), std::make_move_iterator(added.begin()),
                     std::make_move_iterator(added.end()));
      continue;
    }
    delta.reset(handle);
    if (minimap_only) {
      if (last->flower_skin != entity.flower_skin) {
        delta.u8(7U, entity.flower_skin);
        last->flower_skin = entity.flower_skin;
      }
      if (last->alive != entity.alive) {
        delta.u8(ef::render_layer, render_layer(entity));
        last->alive = entity.alive;
      }
      const bool teleported = last->teleport_revision != entity.teleport_revision;
      const auto diff = entity.position - last->position;
      if (teleported || diff.x * diff.x + diff.y * diff.y >= 96.0 * 96.0) {
        const float next_x = static_cast<float>(entity.position.x);
        const float next_y = static_cast<float>(entity.position.y);
        const float prev_x = static_cast<float>(last->position.x);
        const float prev_y = static_cast<float>(last->position.y);
        if (teleported || next_x != prev_x) delta.f32(ef::position_x, next_x);
        if (teleported || next_y != prev_y) delta.f32(ef::position_y, next_y);
        if (teleported && entity.id != state.body) {
          commands.push_back(wire::snap_transform_command(handle));
        }
        last->position = entity.position;
        last->teleport_revision = entity.teleport_revision;
      }
      if (!delta.empty()) {
        records.push_back(delta.finish());
      }
      continue;
    }
    if (entity.kind == world::EntityKind::player || entity.npc_equipment) {
      if (last->orbit_speed != entity.orbit_speed) {
        if (!std::isfinite(entity.orbit_speed)) {
          throw std::runtime_error("Invalid player orbit speed projection");
        }
        delta.f32(ef::orbit_speed, entity.orbit_speed);
      }
    }
    if (entity.kind == world::EntityKind::player) {
      if (last->hel_score != entity.hel_score && (state.rift || world->map().map_id() == "hel")) {
        write_player_score_field(delta, entity.hel_score);
      }
      if (last->petal_reload_multiplier != entity.petal_reload_multiplier) {
        if (!std::isfinite(entity.petal_reload_multiplier) || entity.petal_reload_multiplier < 0) {
          throw std::runtime_error("Invalid player reload multiplier projection");
        }
        delta.f32(ef::petal_reload_multiplier, entity.petal_reload_multiplier);
      }
      if (last->petal_health_bonus != entity.petal_health_bonus) {
        if (!std::isfinite(entity.petal_health_bonus) || entity.petal_health_bonus < 0) {
          throw std::runtime_error("Invalid player petal health bonus projection");
        }
        delta.f32(ef::petal_health_bonus, entity.petal_health_bonus);
      }
      if (last->level != entity.level) {
        if (!entity.level) throw std::runtime_error("Invalid player level projection");
        delta.varuint(ef::player_level, entity.level);
      }
      if (last->rarity != entity.rarity) {
        const auto prarity = world::client_rarity(entity.rarity);
        if (prarity > wire::limits::maximum_rarity) {
          throw std::runtime_error("Invalid player rarity projection");
        }
        delta.varuint(ef::player_rarity, prarity);
      }
      if (last->flower_skin != entity.flower_skin) {
        delta.u8(7U, entity.flower_skin);
      }
      const auto talents = projected_talents(state, entity);
      if (const auto prior = state.last_talents.find(entity.id);
          prior == state.last_talents.end() || prior->second != talents) {
        delta.bytes(ef::talents, talents);
        state.last_talents[entity.id] = talents;
      }
    }
    if (entity.kind == world::EntityKind::player ||
        (entity.npc_equipment && entity.npc_equipment != last->npc_equipment)) {
      const auto equipment = projected_equipment(state, entity);
      if (const auto prior = state.last_equipment.find(entity.id);
          prior == state.last_equipment.end() || prior->second != equipment) {
        write_equipment_fields(
            delta, equipment,
            entity.owner == state.active_account() ? std::optional{state.selected_loadout}
                                                   : std::nullopt);
        state.last_equipment[entity.id] = equipment;
      }
    }
    if (entity.segmented &&
        (last->segment_leader != entity.segment_leader || entered_view(entity.segment_leader))) {
      const auto leader = visible_handle(state, entity.segment_leader);
      if (handle == leader) throw std::runtime_error("Invalid segment leader projection");
      delta.u32(ef::segment_leader, leader);
    }
    if ((entity.native_web || entity.native_projectile_type) &&
        (entered_view(entity.projectile_source) ||
         last->projectile_attached != entity.projectile_attached)) {
      write_projectile_appearance(delta, state, entity);
    }
    if ((entity.kind == world::EntityKind::petal ||
         (entity.kind == world::EntityKind::mob && world::has_shooter_specials(entity.mob))) &&
        !entity.native_web &&
        entity.projectile_source.valid() &&
        (last->projectile_source != entity.projectile_source ||
         entered_view(entity.projectile_source))) {
      write_petal_owner(delta, state, entity);
    }
    if (entity.id != state.body && last->effect_flags != entity.effect_flags) {
      if (entity.effect_flags > wire::limits::maximum_entity_effect_flags) {
        throw std::runtime_error("Invalid entity effect flags");
      }
      delta.u16(ef::effect_flags, entity.effect_flags);
    }
    if (last->petal_flags != entity.petal_flags) {
      delta.u8(ef::petal_flags, entity.petal_flags);
    }
    if (render_flags(*last) != render_flags(entity)) {
      delta.u8(ef::render_flags, render_flags(entity));
    }
    if (entity.kind == world::EntityKind::player) {
      append_player_status_labels(delta, entity, last);
    }
    if (entity.kind == world::EntityKind::mob && entity.mob != world::Mob::leech_body &&
        last->mob_state != entity.mob_state) {
      delta.u8(ef::mob_state, entity.mob_state);
    }
    if (entity.kind == world::EntityKind::mob && last->mob_flags != entity.mob_flags) {
      if (entity.mob_flags > wire::limits::maximum_entity_flags) {
        throw std::runtime_error("Invalid mob flags projection");
      }
      delta.u8(ef::mob_flags, entity.mob_flags);
    }
    if (entity.kind == world::EntityKind::mob &&
        (last->projectile_attached != entity.projectile_attached ||
         last->projectile_source != entity.projectile_source ||
         (entity.projectile_attached && entered_view(entity.projectile_source))) &&
        !delta.has_field(ef::attached_source)) {
      const auto source =
          entity.projectile_attached ? visible_handle(state, entity.projectile_source) : 0u;
      if (handle == source) throw std::runtime_error("Invalid entity attachment");
      delta.u32(ef::attached_source, source);
    }
    if (entity.kind == world::EntityKind::player && last->alive != entity.alive) {
      delta.u8(ef::render_layer, render_layer(entity));
    }
    if (last->kind == world::EntityKind::petal && entity.kind == world::EntityKind::projectile &&
        !delta.has_field(ef::render_layer)) {
      delta.u8(ef::render_layer, 14);
    }
    if (entity.kind == world::EntityKind::player || entity.npc_equipment) {
      const auto flags_now =
          wire::quantized_flower_flags(entity.attack, entity.defend, entity.appearance_flags);
      const auto flags_prev =
          wire::quantized_flower_flags(last->attack, last->defend, last->appearance_flags);
      const auto gaze_now = wire::quantized_gaze(entity.facing);
      const auto gaze_prev = wire::quantized_gaze(last->facing);
      if (flags_now != flags_prev) {
        delta.varuint(ef::flower_flags, flags_now);
      }
      if (gaze_now != gaze_prev) {
        delta.u8(ef::gaze, gaze_now);
      }
    }
    if (static_cast<float>(last->radius) != static_cast<float>(entity.radius)) {
      const float r = static_cast<float>(entity.radius);
      if (!std::isfinite(r) || r <= 0) throw std::runtime_error("Invalid radius projection");
      delta.f32(ef::radius, r);
    }

    // Sparse per-axis position & angle diff with drift-free deadzones and
    // crowded-AOI decorative other-petal staggering (preserving unsent values in
    // *last so slow drift or staggered petals emit exact coordinates next tick).
    const bool teleported = last->teleport_revision != entity.teleport_revision;
    const bool attach_changed = last->projectile_attached != entity.projectile_attached;
    const auto prev_pos = last->projectile_attached ? last->projectile_offset : last->position;
    const auto next_pos = entity.projectile_attached ? entity.projectile_offset : entity.position;
    const float prev_x = static_cast<float>(prev_pos.x);
    const float prev_y = static_cast<float>(prev_pos.y);
    const float next_x = static_cast<float>(next_pos.x);
    const float next_y = static_cast<float>(next_pos.y);
    const auto prev_angle = wire_angle(*last);
    const auto next_angle = wire_angle(entity);
    const bool is_own =
        entity.id == state.body || (entity.owner.valid() && state.owns_account(entity.owner));
    const bool exact_transform = teleported || attach_changed || entity.id == state.body;
    const bool is_other_decor_petal = entity.kind == world::EntityKind::petal && !is_own &&
                                      entity.owner.valid() &&
                                      !always_visible_other_petal(entity.petal);
    const bool is_other_projectile = entity.kind == world::EntityKind::projectile && !is_own &&
                                     !entity.projectile_attached;
    const bool is_squad_flower =
        entity.kind == world::EntityKind::player &&
        std::ranges::find(state.squad_accounts, world->owner_account(entity.owner)) !=
            state.squad_accounts.end();
    const bool offscreen_margin =
        !exact_transform && !is_own && !is_squad_flower && !entity.projectile_attached &&
        (std::abs(entity.position.x - interest_center.x) > visible_half.x + entity.radius ||
         std::abs(entity.position.y - interest_center.y) > visible_half.y + entity.radius);
    const std::uint64_t decor_stagger_mask = extreme_crowded_aoi ? 7u
                                             : very_crowded_aoi  ? 3u
                                                                 : 1u;
    const bool stagger_skip =
        !teleported && !attach_changed &&
        ((crowded_aoi && is_other_decor_petal &&
          (((state.world_tick + entity.id.slot) & decor_stagger_mask) != 0)) ||
         (very_crowded_aoi && is_other_projectile &&
          (((state.world_tick + entity.id.slot) & 1u) != 0)) ||
         (extreme_crowded_aoi && offscreen_margin &&
          (((state.world_tick + entity.id.slot) & 3u) != 0)));
    const float pos_deadzone = offscreen_margin
                                   ? (very_crowded_aoi ? 32.0f : 16.0f)
                               : is_other_decor_petal
                                   ? (extreme_crowded_aoi ? 5.0f : very_crowded_aoi ? 3.5f : 1.5f)
                               : (very_crowded_aoi && is_other_projectile)
                                   ? 3.0f
                               : (extreme_crowded_aoi && !is_own && !is_squad_flower && !exact_transform)
                                   ? 2.0f
                                   : 0.25f;
    const std::uint16_t angle_deadzone =
        offscreen_margin
            ? (very_crowded_aoi ? 4096u : 2048u)
        : is_other_decor_petal
            ? (extreme_crowded_aoi ? 2048u : very_crowded_aoi ? 1024u : 512u)
        : (very_crowded_aoi && is_other_projectile)
            ? 1024u
        : (extreme_crowded_aoi && !is_own && !is_squad_flower && !exact_transform)
            ? 512u
            : 64u;
    const bool send_x =
        !stagger_skip &&
        (teleported || attach_changed ||
         (exact_transform ? (next_x != prev_x) : (std::abs(next_x - prev_x) >= pos_deadzone)));
    const bool send_y =
        !stagger_skip &&
        (teleported || attach_changed ||
         (exact_transform ? (next_y != prev_y) : (std::abs(next_y - prev_y) >= pos_deadzone)));
    const auto ang_diff = static_cast<std::uint16_t>(next_angle - prev_angle);
    const auto ang_dist =
        std::min<std::uint16_t>(ang_diff, static_cast<std::uint16_t>(0u - ang_diff));
    const bool send_angle =
        !stagger_skip &&
        (teleported ||
         (exact_transform ? (next_angle != prev_angle) : (ang_dist >= angle_deadzone)));
    if (send_x) {
      if (!std::isfinite(next_x)) throw std::runtime_error("Invalid basic entity projection");
      delta.f32(ef::position_x, next_x);
    }
    if (send_y) {
      if (!std::isfinite(next_y)) throw std::runtime_error("Invalid basic entity projection");
      delta.f32(ef::position_y, next_y);
    }
    if (send_angle) {
      delta.u16(ef::angle, next_angle);
    }
    if (teleported && entity.id != state.body) {
      // Native command83 consumes these pending coordinates and collapses the
      // 120 ms transform interpolation. The snapshot writes commands after records.
      // Omit it for the viewer's own flower so it stays in phase with the
      // 120 ms camera_x/camera_y lerp on view_handle (which has no snap command).
      commands.push_back(wire::snap_transform_command(handle));
    }

    if (entity.kind == world::EntityKind::player) {
      const auto mana_now = wire::quantized_mana(entity.mana, entity.max_mana);
      const auto mana_prev = wire::quantized_mana(last->mana, last->max_mana);
      if (mana_now != mana_prev) {
        delta.u8(ef::mana, mana_now);
      }
    }

    bool emit_death_source = false;
    {
      const auto hp_now = wire::quantized_health(entity.health, entity.max_health);
      const auto hp_prev = wire::quantized_health(last->health, last->max_health);
      const auto sh_now = wire::quantized_shield(entity.shield, entity.max_health);
      const auto sh_prev = wire::quantized_shield(last->shield, last->max_health);
      const auto hf_now = projected_health_flags(entity);
      const auto hf_prev = projected_health_flags(*last);
      if (hp_now != hp_prev) delta.u8(ef::health, hp_now);
      if (sh_now != sh_prev) delta.u8(ef::shield, sh_now);
      if (hf_now != hf_prev) delta.u8(ef::health_flags, hf_now);
      if ((hp_now != hp_prev || sh_now != sh_prev || hf_now != hf_prev ||
           last->alive != entity.alive) &&
          entity.id == state.body && !entity.alive && all_split_parts_dead(state)) {
        emit_death_source = true;
      }
    }

    if (entity.kind == world::EntityKind::drop && last->drop_count != entity.drop_count) {
      if (!entity.drop_count) throw std::runtime_error("Invalid drop state projection");
      delta.varuint(ef::loot_count, entity.drop_count).u8(ef::loot_flags, 0);
    }

    if (!delta.empty()) {
      records.push_back(delta.finish());
    }
    if (emit_death_source) {
      records.push_back(death_source_record(state));
    }

    const auto prev_facing = last->facing;
    *last = entity;
    if (!send_x) {
      if (entity.projectile_attached) last->projectile_offset.x = prev_pos.x;
      else last->position.x = prev_pos.x;
    }
    if (!send_y) {
      if (entity.projectile_attached) last->projectile_offset.y = prev_pos.y;
      else last->position.y = prev_pos.y;
    }
    if (!send_angle && entity.kind != world::EntityKind::player &&
        entity.kind != world::EntityKind::npc) {
      last->facing = prev_facing;
    }
  }
  // Every selected entity has a handle, so the sorted view and handle map can
  // be walked together even while handles outside the view are retired.
  auto visible = entities.begin();
  for (auto it = state.wire_handles.begin(); it != state.wire_handles.end();) {
    if (visible == entities.end() || visible->entity->id != it->first) {
      const auto cached = state.last_entities.find(it->first);
      auto retiring = state.retiring_entities.find(it->first);
      const bool hidden =
          cached != state.last_entities.end() && hidden_other_petal(state, cached->second);
      if (hidden && retiring != state.retiring_entities.end()) {
        state.retiring_entities.erase(retiring);
        retiring = state.retiring_entities.end();
      }
      bool started_retiring = false;
      if (!hidden && retiring == state.retiring_entities.end() &&
          cached != state.last_entities.end() && cached->second.kind != world::EntityKind::player &&
          !views.find(it->first)) {
        core::EntityId pickup_target;
        std::optional<core::Vec2> pickup_position;
        auto pickup_count = cached->second.drop_count;
        const auto& events = views.events(state.event_cursor);
        if (const auto* event = events.drop_after(it->first, state.event_cursor)) {
          if (const auto* pickup = event->get<world::event::Pickup>()) {
            pickup_target = pickup->collector.entity;
            pickup_count = static_cast<std::uint32_t>(pickup->count());
          } else if (const auto* merge = event->get<world::event::DropMerged>()) {
            pickup_target = merge->destination;
            pickup_count = static_cast<std::uint32_t>(merge->count);
            pickup_position = event->position;
          }
        }
        retiring =
            state.retiring_entities
                .emplace(it->first, LogicalSession::RetiringEntity{world->elapsed() + 0.4,
                                                                   pickup_target, pickup_position})
                .first;
        started_retiring = true;
        delta.reset(it->second);
        // Health rendering has an independent native pass. Clear it in the
        // death update instead of leaving the last living bar during the fade.
        delta.u8(ef::health, 0).u8(ef::shield, 0).u8(ef::health_flags, 0);
        if (pickup_target.valid()) {
          const auto target = state.wire_handles.find(pickup_target);
          if (target != state.wire_handles.end() || pickup_position) {
            if (!pickup_count) throw std::runtime_error("Invalid drop state projection");
            delta.varuint(ef::loot_count, pickup_count).u8(ef::loot_flags, 1);
          } else {
            delta.u8(ef::render_flags, 1);
          }
        } else {
          delta.u8(ef::render_flags, 1);
        }
      }
      if (retiring != state.retiring_entities.end() &&
          world->elapsed() < retiring->second.expires) {
        if (!started_retiring) {
          delta.reset(it->second);
        }
        if (retiring->second.pickup_target.valid()) {
          auto position = retiring->second.pickup_position;
          if (!position) {
            if (const auto* target = views.find(retiring->second.pickup_target)) {
              position = target->position;
            }
          }
          if (position) {
            // Recorded collected drops keep receiving coordinates as they fly.
            // Retain the real native transform and let its interpolation move
            // toward the flower or retained card while the native loot renderer shrinks it.
            delta.f32(ef::position_x, static_cast<float>(position->x))
                .f32(ef::position_y, static_cast<float>(position->y));
          }
        }
        if (!delta.empty()) {
          records.push_back(delta.finish());
        }
        ++it;
        continue;
      }
      if (started_retiring && !delta.empty()) {
        records.push_back(delta.finish());
      }
      deleted.push_back(it->second);
      state.guild_tag_projection.erase(it->second);
      state.last_entities.erase(it->first);
      state.last_equipment.erase(it->first);
      state.last_talents.erase(it->first);
      state.retiring_entities.erase(it->first);
      it = state.wire_handles.erase(it);
    } else {
      ++visible;
      ++it;
    }
  }
  if (player != nullptr && player_body != nullptr) {
    append_petal_slots(state, records);
    append_npc_interaction(state, records, commands, false);
    if (const auto* body = player_body) {
      float next_x = static_cast<float>(body->position.x);
      float next_y = static_cast<float>(body->position.y);
      if (state.camera_glide_steps > 0) {
        const float dx = next_x - state.entity_x;
        const float dy = next_y - state.entity_y;
        const float dist = std::hypot(dx, dy);
        if (dist <= 2.0f || dist > 4000.0f || state.camera_glide_steps == 1) {
          state.camera_glide_steps = 0;
        } else {
          constexpr float alpha = 0.45f;
          next_x = state.entity_x + dx * alpha;
          next_y = state.entity_y + dy * alpha;
          --state.camera_glide_steps;
        }
      }
      const bool x_changed = state.entity_x != next_x;
      const bool y_changed = state.entity_y != next_y;
      if (x_changed || y_changed) {
        state.entity_x = next_x;
        state.entity_y = next_y;
        records.push_back(wire::camera_delta(
            view_handle, x_changed ? std::optional<float>{next_x} : std::nullopt,
            y_changed ? std::optional<float>{next_y} : std::nullopt));
      }
    }
    const auto zoom = static_cast<float>(1 / (1 + world->player_stats(state.life).vision_delta));
    const auto flags = rift_view_flags(state);
    if (state.follow_pending || state.view_zoom != zoom || state.view_flags != flags) {
      state.view_zoom = zoom;
      state.view_flags = flags;
      records.push_back(wire::view_delta(view_handle, state.entity_handle, flags, zoom));
      state.follow_pending = false;
    }
    auto split_handles = collect_split_handles(state);
    if (split_handles != state.last_split_handles) {
      records.push_back(wire::view_split_entities_delta(view_handle, split_handles));
      state.last_split_handles = std::move(split_handles);
      state.profile_refresh_pending = true;
    }
  }
  append_hel_scoreboard(state, records, deleted);
  if (deleted.empty() && records.empty()) {
    return {};
  }
  state.pending_deletions = std::move(deleted);
  return records;
}

}  // namespace florr::app

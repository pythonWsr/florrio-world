#include "world/world_instance.hpp"

#include "world/combat_math.hpp"
#include "world/interactions.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace florr::world {

void WorldInstance::expire_account(core::AccountId account) {
  // Home-map selection can be followed by Ready in the same request batch.
  // Release source authority now, including a not-yet-applied join.
  if (split_groups_.contains(account)) {
    clear_split_group(account, false);
  }
  split_part_owner_.erase(account);
  const auto clear_connection = [this](core::ConnectionId connection) {
    input_queue_.erase(connection);
    respawn_queue_.erase(connection);
    std::erase_if(leave_queue_,
                  [connection](const auto& entry) { return entry.connection == connection; });
  };
  std::erase_if(join_queue_, [account, &clear_connection](const auto& entry) {
    if (entry.account != account) {
      return false;
    }
    clear_connection(entry.connection);
    return true;
  });
  std::erase(expire_queue_, account);
  pending_loadouts_.erase(account);
  pending_names_.erase(account);
  pending_talents_.erase(account);
  pending_levels_.erase(account);
  loadouts_.erase(account);
  names_.erase(account);
  talents_.erase(account);
  levels_.erase(account);
  rift_slots_.erase(account);
  second_chance_ready_.erase(account);
  unrevivable_until_.erase(account);
  unrevivable_duration_.erase(account);
  if (const auto* player = players_.find_account(account)) {
    const auto life = player->life;
    const auto connection = player->controller;
    clear_connection(connection);
    if (life.valid()) {
      std::erase_if(rescue_queue_, [life](const auto& request) {
        return request.rescuer_life == life || request.target_life == life;
      });
    }
    (void)players_.expire(account);
    if (life.valid()) {
      remove_owned_entities(life);
    }
  }
  remove_orphans();
  interest_index_state_ = InterestIndex::unavailable;
}

EntityProfile WorldInstance::new_player_profile(core::AccountId account, core::LifeId life) const {
  EntityProfile profile_value;
  profile_value.kind = EntityKind::player;
  if (const auto found = names_.find(account); found != names_.end() && !found->second.empty()) {
    profile_value.name = found->second;
  } else {
    profile_value.name = "Local guest";
  }
  profile_value.radius = player_radius;
  const auto base = level_base_stats(player_level(account));
  const auto talent = talent_stats(account);
  profile_value.health = level_health(player_level(account), talent.health);
  profile_value.max_health = profile_value.health;
  profile_value.damage = base.body_damage * talent.body_damage;
  profile_value.owner = account;
  profile_value.owner_life = life;
  return profile_value;
}

void WorldInstance::start_hel_second_chance_cooldown(core::AccountId account) {
  if (map_->map_id() != "hel") return;
  const auto talent = talent_stats(account);
  if (talent.second_chance_seconds > 0) {
    second_chance_ready_[account] = std::max(
        second_chance_ready_[account], elapsed_ + talent.second_chance_cooldown);
  }
}

std::optional<core::Vec2> WorldInstance::available_spawn(core::AccountId account) {
  if (map_->map_id() == "hel" || map_->map_id() == "br/main" ||
      map_->map_id() == "br/hel") return available_mark_spawn(account);
  if (const auto entrance = reentry_points_.find(account); entrance != reentry_points_.end()) {
    return safe_near(entrance->second, 256);
  }
  if (const auto* progress = checkpoint_progress(account);
      progress && progress->eligible && progress->map_id == map_->map_id()) {
    for (const auto& checkpoint : map_->checkpoints()) {
      if (checkpoint.id == progress->checkpoint_id && checkpoint.level == progress->tier) {
        if (const auto point = safe_near(checkpoint.center, 256, &checkpoint.shape)) {
          return point;
        }
      }
    }
  }
  const auto& blockers = live_index();
  const auto available = [&](core::Vec2 point) {
    return position_available(point, player_radius, {}, &blockers);
  };
  for (unsigned attempt = 0; attempt < 128; ++attempt) {
    const auto point = map_->spawn_point() + core::Vec2{static_cast<double>(attempt % 16) * 64,
                                                        static_cast<double>(attempt / 16) * 64};
    if (available(point)) {
      return point;
    }
  }
  for (const auto& area : map_->respawn_areas()) {
    const core::Aabb interior{area.bounds.min_x + player_radius, area.bounds.min_y + player_radius,
                              area.bounds.max_x - player_radius, area.bounds.max_y - player_radius};
    if (!interior.valid()) {
      continue;
    }
    if (interior.contains(core::aabb_around(area.center, 0)) && available(area.center)) {
      return area.center;
    }
    for (unsigned sample = 0; sample < 25; ++sample) {
      const core::Vec2 point{std::lerp(interior.min_x, interior.max_x, (sample % 5) / 4.0),
                             std::lerp(interior.min_y, interior.max_y, (sample / 5) / 4.0)};
      if (available(point)) {
        return point;
      }
    }
  }
  return std::nullopt;
}

void WorldInstance::apply_join(const JoinQueueEntry& entry) {
  const auto* previous = players_.find_account(entry.account);
  const auto previous_life = previous ? previous->life : core::LifeId{};
  const bool new_life = !previous || previous->phase == sim::PlayerPhase::departed;
  const auto spawn = new_life ? available_spawn(entry.account) : std::optional{map_->spawn_point()};
  if (!spawn) {
    record(event::JoinRejected{event::SpawnRejection::no_safe_spawn}, {}, {}, map_->spawn_point());
    return;
  }
  const auto result = players_.join(entry.account, entry.connection, *spawn);
  if (!result.ok) {
    record(event::JoinRejected{event::SpawnRejection::player_state}, {}, {}, map_->spawn_point());
    return;
  }
  if (!profile(result.body)) {
    loadouts_.try_emplace(entry.account);
    profiles_[result.body] = new_player_profile(entry.account, result.life);
    refresh_entity_query(result.body);
    start_hel_second_chance_cooldown(entry.account);
    equip_initial_petals(result.life);
    recompute_player_stats(result.life);
    profiles_.at(result.body).health = profiles_.at(result.body).max_health;
    profiles_.at(result.body).status.invulnerable_until =
        elapsed_ + combat_rules_.respawn_protection;
    recharge_petals(result.life);
  }
  const auto* body = store_.find(result.body);
  const auto position = body ? body->position : map_->spawn_point();
  if (previous_life == result.life) record(event::Reattach{}, result.body, result.life, position);
  else record(event::Join{}, result.body, result.life, position);
}

void WorldInstance::remove_owned_entities(core::LifeId life) {
  std::vector<core::EntityId> removed;
  for (const auto& [entity, value] : profiles_) {
    if (value.owner_life == life && value.kind != EntityKind::player &&
        value.kind != EntityKind::drop) {
      removed.push_back(entity);
    }
  }
  for (const auto i : petal_indices(life)) {
    const auto& slot = petal_slots_[i];
    if (slot.crown_source.valid()) removed.push_back(slot.entity);
  }
  for (const auto entity : removed) {
    erase_entity(entity);
  }
  erase_petal_slots([life](const PetalSlot& slot) {
    return slot.owner_life == life || slot.crown_life == life;
  });
  psionic_slots_.erase(life);
  const auto* player = players_.find_life(life);
  if (!player || player->phase != sim::PlayerPhase::dead) {
    sacrifice_mobs_.erase(life);
    marked_lives_.erase(life);
    stats_.erase(life);
  }
  mana_.erase(life);
}

void WorldInstance::remove_orphans() {
  std::vector<core::LifeId> removed_lives;
  for (const auto& [life, indices] : petal_indices_) {
    const auto* player = players_.find_life(life);
    if (!player || player->phase != sim::PlayerPhase::alive) {
      removed_lives.push_back(life);
    }
  }
  std::ranges::sort(removed_lives, {}, [&](auto life) { return petal_indices_.at(life).front(); });
  for (const auto life : removed_lives) {
    remove_owned_entities(life);
  }
  // Direct body erasures (including PlayerRegistry leave/expire/respawn) report
  // their last live ID. Cleanup stays complete without rescanning every mob and
  // petal profile on every simulation tick.
  for (const auto id : orphaned_entities_) {
    const auto* value = profile(id);
    if (!value || store_.find(id)) continue;
    if (value->mob == Mob::termite_mound) termite_mound_ids_.erase(id);
    if (value->kind == EntityKind::mob && value->rarity >= Rarity::super) {
      remove_rare_mob(id, *value);
    }
    mob_brains_.erase(id);
    profiles_.erase(id);
  }
  orphaned_entities_.clear();
}

void WorldInstance::apply_leave(const LeaveQueueEntry& entry) {
  const auto* previous = players_.find_connection(entry.connection);
  const auto life = previous ? previous->life : core::LifeId{};
  const auto account = previous ? previous->account : core::AccountId{};
  const auto slots = talent_stats(account).slots;
  const auto result = players_.leave(entry.connection, entry.kind);
  if (!result.ok) {
    return;
  }
  if (result.bodyRemoved) {
    if (split_groups_.contains(account)) {
      clear_split_group(account, false);
    }
    if (entry.kind != sim::LeaveKind::transfer) second_chance_ready_.erase(account);
    unrevivable_until_.erase(account);
    unrevivable_duration_.erase(account);
    resize_loadout(account, slots, talent_stats(account).slots);
    remove_owned_entities(life);
    remove_orphans();
  }
  record(event::Leave{entry.kind}, {}, life, map_->spawn_point());
}

void WorldInstance::try_sacrifice(const sim::PlayerRecord& player, const PetalSlot& slot,
                                  std::size_t slots, core::Vec2 position) {
  const auto& areas = map_->spawn_areas();
  if (areas.empty()) return;
  const auto summon_area = [](const auto& area) {
    return std::ranges::any_of(area.mobs, [](const auto& entry) {
      return entry.kind != Mob::none && entry.map_object == MapObjectKind::none && entry.weight > 0;
    });
  };
  // NPC regions can cover the entire map ahead of its ordinary mob regions.
  const auto local = std::ranges::find_if(areas, [&](const auto& area) {
    return summon_area(area) && area.contains(position);
  });
  const auto fallback = local == areas.end() ? std::ranges::find_if(areas, summon_area) : local;
  if (fallback == areas.end()) return;
  const auto& pool = fallback->mobs;
  double total = 0;
  for (const auto& entry : pool) total += entry.weight;
  if (total <= 0) return;
  double roll = rng_.unit(core::RngStream::effects) * total;
  const auto picked = std::ranges::find_if(pool, [&](const auto& entry) {
    roll -= entry.weight;
    return roll <= 0;
  });
  if (picked == pool.end() || picked->kind == Mob::none) return;
  const Mob kind = picked->kind;
  const auto& definition = mob_definition(kind);
  const auto rarity = definition.rarities[slot.rarity] ? slot.rarity : Rarity::common;
  // Reserve a valid position and capacity for the entire mob before committing
  // inventory. The world is paused during the synchronous store callback.
  const auto required = static_cast<std::size_t>(std::max(1, behavior(kind).segment_count));
  if (store_.size() + required > maximum_entities) return;
  auto placement = plan_mob_spawn(kind, rarity, position + core::Vec2{40, 0}, 1);
  if (!placement) {
    // Narrow corridors or crowded rooms can block body-clear placement even
    // when the flower died in valid playable space. Fall back to terrain-only
    // search, finer rings around the death point, and finally the death point
    // itself so Sacrifice never silently fails in tight geometry.
    const double radius = sample_mob_radius(kind, rarity, 1);
    const double clearance = GardenMap::mob_wall_radius(radius);
    const core::QuadTree terrain_only(map_->bounds());
    auto point = free_near(position, radius, {}, &terrain_only, kind == Mob::worm);
    if (!point) {
      for (unsigned ring = 0; ring <= 16 && !point; ++ring) {
        const unsigned samples = ring == 0 ? 1 : 16 * ring;
        const double distance = 32.0 * ring;
        for (unsigned sample = 0; sample < samples; ++sample) {
          const double angle = tau * sample / samples;
          const auto candidate = position + core::Vec2{std::cos(angle), std::sin(angle)} * distance;
          if (candidate.finite() && !map_->shortcut(candidate) &&
              !map_->mob_blocked(candidate, radius) && map_->reachable(candidate, clearance)) {
            point = candidate;
            break;
          }
        }
      }
    }
    if (!point && !map_->shortcut(position)) {
      point = position;
    }
    if (point) {
      placement = MobPlacement{*point, radius};
    }
  }
  if (!placement) return;

  if (slot.loadout_slot < active_loadout_slots) {
    auto saved = loadouts_.find(player.account);
    if (saved == loadouts_.end()) return;
    // A higher-rarity Mimic can supply the effect. Consume its Sacrifice source.
    const auto index = slot.mimic ? (slot.loadout_slot + slots - 1) % slots : slot.loadout_slot;
    auto& item = saved->second[index];
    if (item.kind != Petal::sacrifice) return;
    if (sacrifice_handler_) {
      const auto key = sacrifice_key(player.life);
      try {
        if (!external_call([&] {
              return sacrifice_handler_(player.account, key, index, item.rarity);
            })) {
          return;
        }
      } catch (const std::exception&) {
        return;
      }
    }
    item = {};
  }
  const auto summoned = spawn_mob_with_radius(kind, rarity, placement->position, placement->radius);
  if (auto* summoned_body = store_.find(summoned);
      summoned_body && catalog_->mob_behavior(kind).segment_body == Mob::none) {
    const double heading = rng_.unit(core::RngStream::ecology) * tau;
    summoned_body->facing = {std::cos(heading), std::sin(heading)};
  }
  sacrifice_mobs_[player.life] = summoned;
  queue_chat(MobSacrificeAnnouncement{{kind, rarity}});
  record(event::Sacrifice{kind}, summoned, player.life, position);
  break_petal(slot.entity, PetalBreakCause::sacrifice);
}

void WorldInstance::apply_death(core::LifeId life) {
  const auto* player = players_.find_life(life);
  if (!player || player->phase != sim::PlayerPhase::alive) return;
  const auto slots = talent_stats(player->account).slots;
  const auto retained_appearance = flower_appearance(life);
  const auto equipped = petal_indices(life);
  const auto sacrifice = std::ranges::find_if(equipped, [&](std::size_t i) {
    const auto& slot = petal_slots_[i];
    return slot.kind == Petal::sacrifice && store_.find(slot.entity) &&
           petal_enabled(slot) && !petals_disabled(life, slot.kind);
  });
  const auto result = players_.kill(life);
  if (!result.ok) {
    return;
  }
  refresh_entity_query(result.body);
  if (sacrifice != equipped.end()) {
    try_sacrifice(*player, petal_slots_[*sacrifice], slots, store_.find(result.body)->position);
  }
  if (auto found = checkpoints_.find(player->account); found != checkpoints_.end()) {
    auto next = found->second;
    ++next.death_count;
    bool committed = true;
    try {
      if (checkpoint_handler_) {
        committed = external_call([&] { return checkpoint_handler_(player->account, next); });
      }
    } catch (const std::exception&) {
      committed = false;
    }
    if (committed) {
      found->second = next;
    }
  }
  if (player->controller.valid()) {
    input_queue_.erase(player->controller);
  }
  if (auto* value = profile(result.body)) {
    if (value->status.undead_until > 0) {
      prevent_revival(player->account, value->status.undead_unrevivable);
      value->status.undead_until = 0;
    }
    value->death_appearance_flags = retained_appearance;
    if (value->health > 0) {
      value->killer_mob.reset();
      value->poison_death = false;
    }
    value->health = 0;
    if (!catalog_->rift_mode()) value->hel_score = 0;
  }
  const auto damage = last_damage_.find(result.body);
  const auto detail = damage == last_damage_.end() ? DamageEvent{} : damage->second;
  const auto* body = store_.find(result.body);
  using Cause = decltype(event::Death::cause);
  const auto cause = detail.cause == DamageCause::unspecified
                         ? Cause{event::Death::OtherCause::development_kill}
                         : Cause{detail.cause};
  const auto position = body ? body->position : map_->spawn_point();
  if (rift_deaths_) rift_deaths_->push_back({life, detail.owner, position});
  record(event::Death{cause, {detail.attacker, detail.owner, detail.attacker_life}},
         result.body, life, position);
  remove_owned_entities(life);
  resize_loadout(player->account, slots, talent_stats(player->account).slots);
}

void WorldInstance::apply_respawn(const RespawnQueueEntry& entry) {
  const auto* previous = players_.find_connection(entry.connection);
  if (!previous || previous->life != entry.life || previous->phase != sim::PlayerPhase::dead) {
    record(event::RespawnRejected{event::SpawnRejection::player_state},
           {}, entry.life, map_->spawn_point());
    return;
  }
  std::optional<core::Vec2> spawn;
  if (catalog_->rift_mode()) {
    if (const auto* corpse = store_.find(previous->body)) spawn = corpse->position;
  } else {
    spawn = available_spawn(previous->account);
  }
  if (!spawn) {
    record(event::RespawnRejected{event::SpawnRejection::no_safe_spawn},
           {}, entry.life, map_->spawn_point());
    return;
  }
  const auto previous_body = previous->body;
  const auto account = previous->account;
  const auto result = players_.respawn(entry.connection, entry.life, *spawn);
  if (!result.ok) {
    record(event::RespawnRejected{event::SpawnRejection::player_state},
           {}, entry.life, map_->spawn_point());
    return;
  }
  remove_owned_entities(entry.life);
  second_chance_ready_.erase(account);
  start_hel_second_chance_cooldown(account);
  profiles_.erase(previous_body);
  auto profile_value = new_player_profile(account, result.life);
  profile_value.status.invulnerable_until = elapsed_ + combat_rules_.respawn_protection;
  profiles_[result.body] = std::move(profile_value);
  refresh_entity_query(result.body);
  equip_initial_petals(result.life);
  recompute_player_stats(result.life);
  profiles_.at(result.body).health = profiles_.at(result.body).max_health;
  recharge_petals(result.life);
  unrevivable_until_.erase(account);
  unrevivable_duration_.erase(account);
  input_queue_.erase(entry.connection);
  if (const auto* body = store_.find(result.body)) {
    record(event::Respawn{}, result.body, result.life, body->position);
  }
}

void WorldInstance::prevent_revival(core::AccountId account, double duration) {
  if (duration > 0 && elapsed_ + duration > unrevivable_until_[account]) {
    unrevivable_until_[account] = elapsed_ + duration;
    unrevivable_duration_[account] = duration;
  }
}

bool WorldInstance::mark_respawn(core::LifeId life, std::optional<core::Vec2> reserved) {
  const auto* previous = players_.find_life(life);
  if (map_->map_id() != "hel" || !previous || previous->phase != sim::PlayerPhase::dead ||
      !previous->controller.valid() || !marked_lives_.contains(life)) {
    return false;
  }
  const auto account = previous->account;
  const auto connection = previous->controller;
  const auto previous_body = previous->body;
  const auto spawn = reserved ? reserved : available_mark_spawn(account);
  if (!spawn || !spawn->finite() || map_->blocked(*spawn, player_radius) ||
      !position_available(*spawn, player_radius, previous_body) ||
      store_.size() + active_loadout_slots + 1 >= maximum_entities) {
    return false;
  }
  const auto result = players_.respawn(connection, life, *spawn);
  if (!result.ok) return false;
  remove_owned_entities(life);
  profiles_.erase(previous_body);
  second_chance_ready_.erase(account);
  start_hel_second_chance_cooldown(account);
  auto value = new_player_profile(account, result.life);
  value.previous_position = *spawn;
  value.status.invulnerable_until = elapsed_ + combat_rules_.respawn_protection;
  profiles_[result.body] = std::move(value);
  refresh_entity_query(result.body);
  equip_initial_petals(result.life);
  recompute_player_stats(result.life);
  profiles_.at(result.body).health = profiles_.at(result.body).max_health;
  unrevivable_until_.erase(account);
  unrevivable_duration_.erase(account);
  input_queue_.erase(connection);
  respawn_queue_.erase(connection);
  std::erase_if(rescue_queue_, [&](const auto& request) {
    return request.rescuer_life == life || request.target_life == life;
  });
  record(event::Respawn{event::Respawn::Method::dark_mark}, result.body, result.life, *spawn);
  interest_index_state_ = InterestIndex::unavailable;
  return true;
}

bool WorldInstance::rescue_player(core::LifeId rescuer_life, core::LifeId target_life,
                                  double protection, double cooldown, bool attached) {
  const InteractionRules interactions(*this);
  if (!interactions.allows_revival() || rescuer_life == target_life) {
    return false;
  }
  const auto* rescuer = players_.find_life(rescuer_life);
  const sim::Body* npc_rescuer{};
  if (!rescuer) {
    for (const auto entity : npc_ids_) {
      const auto* candidate = store_.find(entity);
      if (candidate && candidate->alive && candidate->life == rescuer_life) {
        npc_rescuer = candidate;
        break;
      }
    }
  }
  const auto* target = players_.find_life(target_life);
  const auto* source_body = rescuer ? store_.find(rescuer->body) : npc_rescuer;
  const auto* target_body = target ? store_.find(target->body) : nullptr;
  const auto* target_profile = target_body ? profile(target_body->id) : nullptr;
  if ((!npc_rescuer && (!rescuer || rescuer->phase != sim::PlayerPhase::alive)) || !source_body ||
      !source_body->alive || !target || target->phase != sim::PlayerPhase::dead ||
      !target->controller.valid() || !target_body || !target_profile ||
      interactions.corrupted(target_life) ||
      (!attached && (source_body->position - target_body->position).length() > 250) ||
      unrevivable_until_[target->account] > elapsed_) {
    return false;
  }
  // Revive at the corpse; the normal contact pass separates overlapping bodies.
  const auto spawn = target_body->position;
  if (!spawn.finite()) {
    return false;
  }
  const auto old_body = target->body;
  const auto target_account = target->account;
  const auto target_connection = target->controller;
  const auto source_id = source_body->id;
  const auto source_account = rescuer ? rescuer->account : core::AccountId{};
  const auto source_mob = npc_rescuer ? profile(source_id)->mob : Mob::none;
  auto next_profile = *target_profile;
  const auto revived = players_.respawn(target_connection, target_life, spawn);
  if (!revived.ok) {
    return false;
  }
  remove_owned_entities(target_life);
  profiles_.erase(old_body);
  next_profile.owner_life = revived.life;
  next_profile.health = next_profile.max_health;
  next_profile.status = {};
  next_profile.status.invulnerable_until = elapsed_ + protection;
  next_profile.killer_mob.reset();
  next_profile.poison_death = false;
  next_profile.knockback = {};
  profiles_[revived.body] = std::move(next_profile);
  refresh_entity_query(revived.body);
  equip_initial_petals(revived.life);
  prevent_revival(target_account, cooldown);
  input_queue_.erase(target_connection);
  respawn_queue_.erase(target_connection);
  record(event::Rescue{protection, {source_id, source_account, rescuer_life}},
         revived.body, revived.life, spawn);
  queue_chat(PlayerRevivedAnnouncement{owner_account(target_account), owner_account(source_account),
                                       source_mob});
  return true;
}

bool WorldInstance::apply_input(const InputQueueEntry& entry, double dt, bool continuing) {
  const auto* current = players_.find_life(entry.life);
  const auto* current_profile = current ? profile(current->body) : nullptr;
  double speed_scale = player_stats(entry.life).speed_multiplier;
  if (current_profile) {
    speed_scale *= current_profile->status.movement_scale(elapsed_);
    // The wiki establishes slower underground movement but not its exact rate.
    if (current_profile->status.burrow_until > elapsed_) {
      speed_scale *= 0.5;
    }
  }
  const double speed = 312.5 * std::max(0.01, speed_scale);
  const auto* body_before = current ? store_.find(current->body) : nullptr;
  const auto previous_position = body_before ? body_before->position : core::Vec2{};
  const auto status =
      continuing
          ? players_.continue_input(entry.connection, entry.life, dt, speed, 100.0, 1e-3)
          : players_.apply_input(entry.connection, entry.life, entry.input, dt, speed, 100.0, 1e-3);
  if (status == sim::InputApplyStatus::rejected) {
    record(event::InputRejected{entry.input.sequence}, {}, entry.life, map_->spawn_point());
    return false;
  }
  const auto* player = players_.find_connection(entry.connection);
  const auto* body = player ? store_.find(player->body) : nullptr;
  if (body) {
    if (body->position != previous_position) refresh_entity_query(body->id);
    if (status == sim::InputApplyStatus::applied) {
      record(event::Move{entry.input.distance}, body->id, entry.life, body->position);
    } else {
      record(event::Stop{entry.input.distance}, body->id, entry.life, body->position);
    }
  }
  return true;
}

void WorldInstance::update_knockback(double dt, const TickTasks& tasks) {
  // Sewers Bubble bursts and isolated collision tails fit 0.992/ms damping.
  // Profiles use units/second; the recording's integral scale is 125 ms.
  constexpr double drag_scale = limits::spring_drag_scale;
  constexpr double velocity_epsilon_seconds = 2.220446049250313e-13;
  const double retention = std::pow(limits::spring_damping_per_ms, dt * 1000);
  using Moved = std::vector<core::EntityId>;
  const auto moved = tasks.collect<Moved>(profiles_.slot_count(), 2048, [&](std::size_t slot,
                                                                           Moved& changes) {
    auto* entry = profiles_.find_slot(slot);
    if (!entry) return;
    auto& [entity, value] = *entry;
    value.knockback_displacement = {};
    const bool ground_uranium = value.kind == EntityKind::petal &&
                                value.petal == Petal::uranium && !value.orbit;
    const bool ground_throwable =
        ground_uranium ||
        (value.kind == EntityKind::petal && !value.orbit &&
         (value.petal == Petal::honey || value.petal == Petal::monstera));
    if (value.kind != EntityKind::player && value.kind != EntityKind::mob &&
        value.kind != EntityKind::npc &&
        value.petal != Petal::moon && value.petal != Petal::wax && !ground_throwable) {
      return;
    }
    const bool charging = value.kind == EntityKind::player && value.portal_charging &&
                          value.portal_center.has_value();
    if (!charging && value.knockback == core::Vec2{}) {
      return;
    }
    auto* body = store_.find(entity);
    if (!body || !body->alive) {
      return;
    }
    const auto* player = charging ? players_.find_life(body->life) : nullptr;
    const bool portal_pull =
        player && player->phase == sim::PlayerPhase::alive && player->controller.valid();
    if (charging && !portal_pull && value.knockback == core::Vec2{}) {
      return;
    }
    auto* brain = mob_brains_.find(entity);
    if (value.status.burrow_until > elapsed_ ||
        (brain && (brain->underground || value.mob == Mob::worm)) || value.mob == Mob::sponge ||
        (value.kind == EntityKind::npc && value.map_object != MapObjectKind::trader) ||
        (value.kind == EntityKind::mob &&
         behavior(value.mob).mechanic("immovable", 0) != 0)) {
      value.knockback = {};
      return;
    }
    const auto before = body->position;
    if (portal_pull) {
      // Sewers-Battery t4055092..5110: an inward kick, rotated +pi/5,
      // is 300*(1-r^2/100^2) units/s per source tick. It shares the usual
      // .992/ms inertia; a fixed-radius presentation orbit loses the overshoot.
      // Preserve recorded 25..32ms updates. Outside that cadence, substep and
      // scale by a local 30ms reference rather than making a 50ms host slower.
      const bool resample = dt > .045 || dt < .015;
      const int steps = resample ? std::max(1, static_cast<int>(std::ceil(dt / .03))) : 1;
      const double seconds = dt / steps;
      const double weight = resample ? seconds / .03 : 1;
      const double damping = std::pow(.992, seconds * 1000);
      auto force_position = value.previous_position;
      for (int step = 0; step < steps; ++step) {
        const auto inward = *value.portal_center - force_position;
        const double distance = inward.length();
        const auto direction = core::normalized_or(inward, {1, 0}, 1e-9);
        constexpr double cosine = 0.8090169943749474241;  // cos(pi/5)
        constexpr double sine = 0.5877852522924731292;    // sin(pi/5)
        const auto pull = core::rotate(direction, cosine, sine);
        value.knockback += pull * (300 * weight * std::max(0.0, 1 - distance * distance / 10000));
        const auto travel = value.knockback * (drag_scale * (1 - damping) / 1000);
        body->position = map_->resolve_move(body->position, travel, value.radius);
        value.knockback = value.knockback * damping;
        force_position = body->position;
      }
    } else {
      const auto travel = value.knockback * ((drag_scale - retention * drag_scale) / 1000);
      body->position = ground_uranium
                           ? before + travel
                       : value.kind == EntityKind::mob || value.petal == Petal::moon ||
                                 value.petal == Petal::wax
                           ? map_->resolve_mob_move(before, travel, value.radius)
                           : map_->resolve_move(before, travel, value.radius);
      value.knockback = value.knockback * retention;
    }
    value.knockback_displacement = body->position - before;
    if (std::abs(value.knockback.x) < velocity_epsilon_seconds) {
      value.knockback.x = 0;
    }
    if (std::abs(value.knockback.y) < velocity_epsilon_seconds) {
      value.knockback.y = 0;
    }
    if (body->position != before) changes.push_back(entity);
  });
  for (const auto& block : moved) {
    for (const auto entity : block) refresh_entity_query(entity);
  }
}

bool WorldInstance::sync_split_group(core::AccountId owner, core::ConnectionId base_connection,
                                     std::size_t part_count, std::size_t active_index,
                                     std::span<const Loadout> part_loadouts,
                                     std::span<const TalentSet> part_talents) {
  if (!owner.valid() || !base_connection.valid() || part_count < 2 || part_count > 3 ||
      part_loadouts.size() != part_count || part_talents.size() != part_count) {
    return false;
  }
  const auto* base = players_.find_account(owner);
  if (!base || base->phase == sim::PlayerPhase::departed || !base->body.valid()) {
    return false;
  }
  auto& group = split_groups_[owner];
  bool topology_changed = group.parts.size() != part_count;
  if (group.parts.empty()) {
    group.parts.push_back(owner);
  }
  while (group.parts.size() > part_count) {
    const auto dropped = group.parts.back();
    group.parts.pop_back();
    split_part_owner_.erase(dropped);
    expire_account(dropped);
  }
  core::Vec2 anchor = spawn_point();
  const auto active_for_anchor = std::min(active_index, group.parts.size() - 1);
  if (const auto* active_player = players_.find_account(group.parts[active_for_anchor])) {
    if (const auto* active_body = store_.find(active_player->body)) {
      anchor = active_body->position;
    }
  } else if (const auto* base_body = store_.find(base->body)) {
    anchor = base_body->position;
  }
  const auto owner_name = names_.find(owner);
  const auto owner_level = player_level(owner);
  const auto owner_rift_slots = rift_slots_.find(owner);
  for (std::size_t idx = 1; idx < part_count; ++idx) {
    const auto part_acc = split_part_account(owner, static_cast<std::uint8_t>(idx));
    const auto part_conn = split_part_connection(base_connection, static_cast<std::uint8_t>(idx));
    if (idx >= group.parts.size()) {
      group.parts.push_back(part_acc);
    } else {
      group.parts[idx] = part_acc;
    }
    split_part_owner_[part_acc] = owner;
    if (owner_name != names_.end()) {
      names_[part_acc] = owner_name->second;
    }
    levels_[part_acc] = owner_level;
    if (owner_rift_slots != rift_slots_.end()) {
      rift_slots_[part_acc] = owner_rift_slots->second;
    }
    const auto* existing = players_.find_account(part_acc);
    if (!existing || existing->phase == sim::PlayerPhase::departed || !existing->body.valid()) {
      if (!catalog_->rift_mode()) {
        talents_.insert_or_assign(part_acc, ActiveTalents{part_talents[idx]});
        pending_talents_.erase(part_acc);
      }
      loadouts_[part_acc] = part_loadouts[idx];
      pending_loadouts_.erase(part_acc);
      const core::Vec2 offset =
          idx == 1 ? core::Vec2{55.0, 0.0} : core::Vec2{-55.0, 35.0};
      auto spawn = safe_near(anchor + offset, 128);
      if (!spawn) spawn = safe_near(anchor, 256);
      const auto point = spawn.value_or(anchor);
      const auto joined = players_.join(part_acc, part_conn, point);
      topology_changed = topology_changed || joined.ok;
      if (joined.ok && !profile(joined.body)) {
        profiles_[joined.body] = new_player_profile(part_acc, joined.life);
        refresh_entity_query(joined.body);
        start_hel_second_chance_cooldown(part_acc);
        equip_initial_petals(joined.life);
        recompute_player_stats(joined.life);
        profiles_.at(joined.body).health = profiles_.at(joined.body).max_health;
        profiles_.at(joined.body).status.invulnerable_until =
            elapsed_ + combat_rules_.respawn_protection;
        recharge_petals(joined.life);
        record(event::Join{}, joined.body, joined.life, point);
      }
    } else {
      if (existing->controller != part_conn) {
        (void)players_.join(part_acc, part_conn, anchor);
      }
      if (!catalog_->rift_mode() && player_talents(part_acc) != part_talents[idx]) {
        pending_talents_[part_acc] = part_talents[idx];
      }
      if (const auto* saved = loadout(part_acc); !saved || *saved != part_loadouts[idx]) {
        pending_loadouts_[part_acc] = part_loadouts[idx];
      }
    }
  }
  group.active_index = std::min(active_index, part_count - 1);
  if (topology_changed) interest_index_state_ = InterestIndex::pending;
  return true;
}

void WorldInstance::set_split_active(core::AccountId owner, std::size_t active_index) {
  const auto found = split_groups_.find(owner);
  if (found == split_groups_.end() || active_index >= found->second.parts.size()) {
    return;
  }
  auto& group = found->second;
  if (group.active_index != active_index && group.active_index < group.parts.size()) {
    if (const auto* previous = players_.find_account(group.parts[group.active_index])) {
      if (previous->controller.valid()) {
        input_queue_.erase(previous->controller);
      }
      if (previous->phase == sim::PlayerPhase::alive) {
        if (const auto* body = store_.find(previous->body)) {
          (void)players_.relocate(previous->life, body->position);
        }
      }
    }
  }
  group.active_index = active_index;
}

void WorldInstance::clear_split_group(core::AccountId owner, bool preserve_active_position) {
  const auto found = split_groups_.find(owner);
  if (found == split_groups_.end()) {
    return;
  }
  const auto group = std::move(found->second);
  split_groups_.erase(found);
  if (preserve_active_position && group.active_index > 0 &&
      group.active_index < group.parts.size()) {
    const auto* active = players_.find_account(group.parts[group.active_index]);
    const auto* active_body = active ? store_.find(active->body) : nullptr;
    const auto* active_profile = active_body ? profile(active_body->id) : nullptr;
    const auto* base = players_.find_account(owner);
    if (active && active->phase == sim::PlayerPhase::alive && active_body && active_profile && base) {
      const auto target_pos = active_body->position;
      const double target_health = active_profile->health;
      if (base->phase == sim::PlayerPhase::alive) {
        if (players_.relocate(base->life, target_pos)) {
          refresh_entity_query(base->body);
        }
      } else if (base->phase == sim::PlayerPhase::dead && base->controller.valid()) {
        const auto old_body = base->body;
        const auto old_life = base->life;
        const auto revived = players_.respawn(base->controller, old_life, target_pos);
        if (revived.ok) {
          remove_owned_entities(old_life);
          profiles_.erase(old_body);
          auto next = new_player_profile(owner, revived.life);
          next.previous_position = target_pos;
          next.status.invulnerable_until = elapsed_ + combat_rules_.respawn_protection;
          profiles_[revived.body] = std::move(next);
          refresh_entity_query(revived.body);
          equip_initial_petals(revived.life);
          recompute_player_stats(revived.life);
          auto& prof = profiles_.at(revived.body);
          prof.health = std::clamp(target_health, 1.0, prof.max_health);
          unrevivable_until_.erase(owner);
          unrevivable_duration_.erase(owner);
          record(event::Respawn{}, revived.body, revived.life, target_pos);
        }
      }
    }
  }
  for (std::size_t idx = 1; idx < group.parts.size(); ++idx) {
    split_part_owner_.erase(group.parts[idx]);
    expire_account(group.parts[idx]);
  }
  interest_index_state_ = InterestIndex::unavailable;
}

void WorldInstance::update_split_groups(double dt) {
  if (split_groups_.empty()) return;
  constexpr double max_split_tether = 1200.0;
  constexpr double corpse_tether = 64.0;
  for (const auto& [owner, group] : split_groups_) {
    (void)owner;
    if (group.parts.size() < 2) continue;
    std::size_t anchor_index = std::min(group.active_index, group.parts.size() - 1);
    const auto* anchor_player = players_.find_account(group.parts[anchor_index]);
    if (!anchor_player || anchor_player->phase != sim::PlayerPhase::alive ||
        !store_.find(anchor_player->body)) {
      for (std::size_t idx = 0; idx < group.parts.size(); ++idx) {
        if (const auto* candidate = players_.find_account(group.parts[idx]);
            candidate && candidate->phase == sim::PlayerPhase::alive &&
            store_.find(candidate->body)) {
          anchor_index = idx;
          anchor_player = candidate;
          break;
        }
      }
    }
    const auto* anchor_body = anchor_player ? store_.find(anchor_player->body) : nullptr;
    if (!anchor_player || !anchor_body) continue;
    const bool anchor_alive = anchor_player->phase == sim::PlayerPhase::alive;
    const auto anchor_pos = anchor_body->position;
    for (std::size_t idx = 0; idx < group.parts.size(); ++idx) {
      if (idx == anchor_index) continue;
      const auto* part = players_.find_account(group.parts[idx]);
      auto* body = part ? store_.find(part->body) : nullptr;
      if (!part || !body || part->phase == sim::PlayerPhase::departed) continue;
      const auto delta = anchor_pos - body->position;
      const double distance = delta.length();
      if (part->phase == sim::PlayerPhase::alive) {
        if (distance <= max_split_tether) continue;
        const double excess = distance - max_split_tether;
        const double speed = 312.5 * std::max(0.5, player_stats(part->life).speed_multiplier);
        const double pull = std::min(excess + speed * dt,
                                     std::max(speed * dt, excess * std::min(1.0, 6.0 * dt)));
        const auto step_vec = core::normalized_or(delta, {1, 0}, 1e-9) * pull;
        const auto next = map_->resolve_move(body->position, step_vec, player_radius);
        if (next != body->position) {
          body->position = next;
          refresh_entity_query(body->id);
        } else if (distance > max_split_tether * 2.0) {
          if (const auto snapped = safe_near(anchor_pos, 128, nullptr, body->id)) {
            body->position = *snapped;
            refresh_entity_query(body->id);
          }
        }
      } else if (part->phase == sim::PlayerPhase::dead && anchor_alive &&
                 distance > corpse_tether) {
        const double drift = std::min(distance - corpse_tether, 80.0 * dt);
        const auto step_vec = core::normalized_or(delta, {1, 0}, 1e-9) * drift;
        const auto next = map_->resolve_move(body->position, step_vec, player_radius);
        if (next != body->position) {
          body->position = next;
          refresh_entity_query(body->id);
        }
      }
    }
  }
}

}  // namespace florr::world

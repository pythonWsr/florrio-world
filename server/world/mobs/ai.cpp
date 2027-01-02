#include "world/world_instance.hpp"

#include "world/mobs/targets.hpp"
#include "world/combat_math.hpp"
#include "world/rarity_radius.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace florr::world {

void WorldInstance::update_mecha_cogwheels(core::EntityId entity, EntityProfile& mob,
                                           MobBrain& brain, double dt) {
  const auto& behavior = *brain.behavior;
  const auto* rules = definition_for_rarity(Petal::cog, mob.rarity);
  const auto* body = store_.find(entity);
  if (!rules || !body) {
    return;
  }
  const auto count = static_cast<std::size_t>(
      std::clamp(static_cast<int>(behavior.mechanic("petalCountCommon", 5)) +
                     static_cast<int>(client_rarity(mob.rarity)) *
                         static_cast<int>(behavior.mechanic("petalCountPerRarity", 1)),
                 1, static_cast<int>(behavior.mechanic("petalCountMax", 10))));
  if (brain.cogwheels.empty()) {
    brain.cogwheels.resize(count);
    brain.cogwheel_reload_at.resize(count);
  }
  const auto origin = body->position;
  const double before = std::floor(brain.cogwheel_step_progress);
  brain.cogwheel_step_progress += dt / std::max(.01, behavior.mechanic("cogwheelStepSeconds", .8));
  brain.cogwheel_phase =
      std::fmod(brain.cogwheel_phase + (std::floor(brain.cogwheel_step_progress) - before) *
                                           behavior.mechanic("cogwheelStepRadians", 1),
                tau);
  const double radius = behavior.mechanic("cogwheelPetalRadius", 13);
  // The forcing point is distinct from each Cog's spring-driven position.
  const double orbit_radius = mob.radius * behavior.mechanic("cogwheelOrbitRadiusPerRadius", 1) +
                              behavior.mechanic("cogwheelOrbitOffset", 100);
  for (std::size_t index = 0; index < brain.cogwheels.size(); ++index) {
    auto cog = brain.cogwheels[index];
    if (!store_.find(cog)) {
      if (elapsed_ + 1e-9 < brain.cogwheel_reload_at[index] || store_.size() >= maximum_entities) {
        continue;
      }
      cog = spawn_entity(EntityKind::petal, petal_definition(Petal::cog).name, origin, radius,
                         rules->health.value_or(1), mob.owner, mob.owner_life);
      brain.cogwheels[index] = cog;
      auto& petal = profiles_.at(cog);
      petal.petal = Petal::cog;
      petal.rarity = mob.rarity;
      petal.damage = rules->damage.value_or(0);
      petal.hostile = !mob.owner.valid();
      petal.orbit = true;
      petal.projectile_source = entity;
      record(event::MobCogwheel{radius}, cog, mob.owner_life, origin);
    }
    auto& petal = profiles_.at(cog);
    petal.orbit_radius = orbit_radius;
    petal.orbit_phase = brain.cogwheel_phase + tau * static_cast<double>(index) /
                                                   static_cast<double>(brain.cogwheels.size());
    const auto target =
        origin +
        core::Vec2{std::cos(petal.orbit_phase), std::sin(petal.orbit_phase)} * orbit_radius;
    auto* petal_body = store_.find(cog);
    petal_body->position =
        advance_orbit_spring(petal_body->position, target, petal.orbit_velocity, dt);
    refresh_entity_query(cog);
  }
}

bool WorldInstance::MobTargets::lod_due(core::Vec2 position, std::uint32_t slot,
                                       std::uint64_t tick) const {
  // Matching low three bits runs every tier. Otherwise matching parity
  // needs only the outer view, and opposite parity needs the inner view.
  const auto phase = tick ^ slot;
  if ((phase & 7) == 0) return true;
  const bool half_rate_due = (phase & 1) == 0;
  const auto point = core::aabb_around(position, 0);
  if (!lod_grid) {
    return std::ranges::any_of(lod_views, [&](const LodView& view) {
      return (half_rate_due ? view.half_rate : view.full_rate).contains(point);
    });
  }
  return lod_grid->any(point, [&](std::uint32_t index) {
    return half_rate_due || lod_views[index].full_rate.contains(point);
  });
}

void WorldInstance::update_mobs(double dt, const TickTasks& tasks) {
  MobTargets candidates(*this);
  auto& targets = candidates.targets;
  std::vector<core::EntityId> expired_summons;
  for_each_profile_of_kind(EntityKind::mob, [&](core::EntityId entity, const EntityProfile& value) {
    if ((value.owner.valid() || value.mob == Mob::termite_mound ||
         (value.mob == Mob::tomb && value.health <= 0)) &&
        value.lifetime > 0 &&
        elapsed_ + 1e-9 >= value.lifetime) {
      expired_summons.push_back(entity);
    }
  });
  for (const auto entity : expired_summons) {
    const auto* value = profile(entity);
    const auto* body = store_.find(entity);
    if (value && body) {
      // Keep the native death/retirement projection, without rolling wild-mob
      // drops or granting a kill for a summon whose duration simply elapsed.
      if (value->mob != Mob::tomb) {
        record(event::Death{event::Death::OtherCause::summon_expired, {}},
               entity, value->owner_life, body->position);
      }
    }
    erase_entity(entity);
  }
  std::vector<core::EntityId> hatchlings;
  for (const auto& [entity, brain] : mob_brains_) {
    if (!(brain.hatch_at > 0 && elapsed_ >= brain.hatch_at)) {
      continue;
    }
    const auto* value = profile(entity);
    if (value && value->health > 0) {
      hatchlings.push_back(entity);
    }
  }
  for (const auto egg : hatchlings) {
    hatch_ant_egg(egg);
  }
  collect_mob_targets(candidates);
  candidates.prepare_sight(tasks);
  const auto due = [&](const sim::Body& body) {
    if (const auto* sample = candidates.sample(body)) return sample->due;
    return candidates.lod_due(body.position, body.id.slot, tick_);
  };
  std::vector<std::vector<core::EntityId>> segments;
  std::vector<std::pair<core::EntityId, double>> carried_attacks;
  const std::size_t slot_limit = profiles_.slot_count();
  for (std::size_t slot = 0; slot < slot_limit; ++slot) {
    if (!profile_slot_is_kind(slot, EntityKind::mob)) continue;
    auto* entry = profiles_.find_slot(slot);
    if (!entry) continue;
    auto& [entity, mob] = *entry;
    if (mob.kind != EntityKind::mob || mob.map_object != MapObjectKind::none || mob.health <= 0) {
      continue;
    }
    auto* body = store_.find(entity);
    if (!body || !body->alive) {
      continue;
    }

    if (mob.mob == Mob::gambler && elapsed_ >= mob.npc_next_chat) update_npc_chat(entity);
    auto& brain = mob_brains_[entity];
    if (brain.segment_index && brain.leader.valid()) {
      // Recycled slots can put the tail before its head. Resolve links in
      // chain order after the heads (including newly promoted heads) move.
      if (segments.size() <= brain.segment_index) {
        segments.resize(brain.segment_index + 1);
      }
      segments[brain.segment_index].push_back(entity);
      continue;
    }
    if (!brain.behavior) {
      brain.behavior = &catalog_->mob_behavior(mob.mob);
      brain.underground = mob.mob == Mob::worm;
      if (brain.underground) {
        brain.burrow_until = elapsed_ + brain.behavior->mechanic("burrowSeconds", 2.0);
      }
      brain.home = body->position;
      brain.wander_direction = core::normalized_or(body->facing, {1, 0}, 1e-9);
      if (mob.mob == Mob::starfish) {
        // Ocean-2 keeps the same spin direction across successive attacks.
        brain.strafe_direction = rng_.unit(core::RngStream::ecology) < .5 ? -1 : 1;
      }
      brain.wander_until = elapsed_ + brain.behavior->mechanic("wanderMinSeconds", 1.0);
      brain.attack_timer = elapsed_ + brain.behavior->mechanic("firstAttackDelay", 0.6);
      brain.lightning_timer = elapsed_ + 1.0;
      brain.summon_timer =
          elapsed_ +
          (mob.mob == Mob::garbage ? brain.behavior->mechanic("flySpawnIntervalSeconds", 10) : 1.0);
      brain.trail_timer = elapsed_ + 0.5;
      brain.aura_timer = elapsed_ + 1.0;
      brain.teleport_timer = elapsed_ + 2.0;
      brain.dash_cooldown = elapsed_ + 2.0;
      brain.special_cooldown = elapsed_ + brain.behavior->mechanic("specialIntervalSeconds", 8.0);
      if (mob.rarity >= Rarity::super && has_shooter_specials(mob.mob)) {
        brain.summon_timer = elapsed_ + 5;
        const double minimum = brain.behavior->mechanic("specialIntervalSeconds", 10);
        const double maximum = brain.behavior->mechanic("specialIntervalMaxSeconds", 15);
        brain.special_cooldown = elapsed_ + minimum +
            rng_.unit(core::RngStream::ecology) * std::max(0.0, maximum - minimum);
      }
      brain.follow_distance = mob.radius * 2.2;
    }
    if (brain.hatch_time == elapsed_) {
      continue;
    }

    // Combat timers and follower chains (including the Centipede burial
    // wave) need every tick. Other mobs integrate skipped time on their slot.
    const bool full_rate = brain.target.valid() || brain.provoked || brain.teleport_at > 0 ||
                           brain.shooter_special != ShooterSpecial::none ||
                           brain.flee_until > elapsed_ || brain.leader.valid() ||
                           (mob.mob == Mob::centipede_desert && brain.underground) ||
                           (mob.mob == Mob::worm && (brain.surface_at > 0 || !brain.underground)) ||
                           (mob.mob == Mob::sandstorm && mob.rarity >= Rarity::super &&
                            !mob.owner.valid()) ||
                           // Idle Diggers still use LOD; once Corruption makes one hostile,
                           // its active chase follows the full-rate combat path.
                           (mob.mob == Mob::digger && mob.corrupted_digger) ||
                           mob.status.undead(elapsed_) || mob.mob == Mob::beetle_pharaoh ||
                           mob.mob == Mob::ghost;
    if (!full_rate && !due(*body)) {
      brain.lod_pending_dt += dt;
      continue;
    }
    const double mob_dt = brain.lod_pending_dt + dt;
    brain.lod_pending_dt = 0;
    const auto& value = *brain.behavior;
    if (mob.mob == Mob::digger) {
      if (!mob.corrupted_digger) {
        if (!mob.digger_owner.valid() && !mob.owner.valid() &&
            map_->map_id().starts_with("ant_hole")) {
          core::AccountId first_alive;
          core::LifeId first_life;
          for (const auto& [account, player] : players_.present()) {
            if (player.phase != sim::PlayerPhase::alive) continue;
            if (!first_alive.valid()) {
              first_alive = account;
              first_life = player.life;
            }
            if (candidates.interactions.corrupted(player.life)) {
              mob.digger_owner = account;
              mob.digger_owner_life = player.life;
              break;
            }
          }
          if (!mob.digger_owner.valid() && first_alive.valid()) {
            mob.digger_owner = first_alive;
            mob.digger_owner_life = first_life;
          }
        }
        const auto owner_account = mob.digger_owner.valid() ? mob.digger_owner : mob.owner;
        if (owner_account.valid()) {
          if (const auto* owner_player = players_.find_account(owner_account);
              owner_player && owner_player->phase == sim::PlayerPhase::alive &&
              candidates.interactions.corrupted(owner_player->life)) {
            mob.corrupted_digger = true;
            brain.target = {};
            brain.aggro = false;
          }
        }
      }
      brain.defensive =
          mob.health < mob.max_health * value.mechanic("defensiveHealthFraction", .05);
      DamageEvent decay;
      decay.target = entity;
      decay.amount = -mob.max_health * mob_dt / value.mechanic("lifespanSeconds", 180);
      decay.kind = DamageKind::true_damage;
      decay.cause = DamageCause::digger_decay;
      apply_damage(decay);
    }
    if (mob.mob == Mob::moth && brain.last_damage_time > 0 &&
        elapsed_ - brain.last_damage_time <= mob_dt + 1e-9) {
      brain.fled = true;
    }
    const bool was_defensive = brain.defensive;
    if (mob.mob == Mob::starfish) {
      const double fraction = mob.max_health > 0 ? mob.health / mob.max_health : 1;
      if (mob.status.heal_reduction >= 1 || fraction >= 1) {
        brain.defensive = false;
      } else if (fraction < value.mechanic("defensiveHealthFraction", 0.5)) {
        brain.defensive = true;
      }
      if (brain.defensive) {
        DamageEvent heal;
        heal.target = entity;
        heal.amount = mob.max_health *
                      value.mechanic("regenPercentMaxHealthPerSecond", 100.0 / 3) / 100 * mob_dt;
        heal.cause = DamageCause::starfish_regeneration;
        apply_damage(heal);
      }
    }
    if (mob.mob == Mob::shell &&
        elapsed_ - brain.last_damage_time >= value.mechanic("shieldRegenDelay", 5)) {
      // Ocean-2 526145..526165: body stays 82/255 while shield recharges.
      // A full-health requirement in the wiki conflicts with this current capture.
      mob.status.shield =
          std::min(mob.status.shield_max,
                   mob.status.shield +
                       mob.max_health * value.mechanic("shieldRegenPerSecond", 0.05) * mob_dt);
    }
    if (mob.mob == Mob::dandelion && !brain.dandelion_seeded) {
      initialize_dandelion_missiles(entity, mob, brain);
      body = store_.find(entity);
    }
    if (mob.mob == Mob::hornet || mob.mob == Mob::wasp || mob.mob == Mob::wasp_hel || mob.mob == Mob::wasp_mecha ||
        mob.mob == Mob::scorpion) {
      initialize_mounted_missile(entity, mob, brain);
      body = store_.find(entity);
    }

    // Silverfish spawn holding a Garbage of their own rarity.
    if (value.carry_mob != Mob::none && !brain.carry_spawned) {
      brain.carry_spawned = true;
      const auto origin = body->position;
      const auto life = body->life;
      const double carried_radius = sample_mob_radius(value.carry_mob, mob.rarity);
      const double offset = mob.radius + carried_radius;
      const bool natural = mob.spawn_area.has_value();
      const double exclusion = tick_tuning_.spawn_exclusion_radius;
      const double link_radius = std::min(mob.radius, carried_radius);
      const auto wall_clear = [&](core::Vec2 candidate) {
        return candidate.finite() && !map_->mob_blocked(candidate, carried_radius) &&
               map_->mob_path_clear(origin, candidate, link_radius);
      };
      const auto min_player_distance = [&](core::Vec2 candidate) {
        double nearest = std::numeric_limits<double>::infinity();
        players_.for_each_present([&](const auto& player) {
          if (player.phase != sim::PlayerPhase::alive) return;
          if (const auto* player_body = store_.find(player.body); player_body && player_body->alive) {
            nearest = std::min(nearest, (player_body->position - candidate).length());
          }
        });
        return nearest;
      };
      const double required_clearance =
          natural ? (exclusion + carried_radius) : (player_radius + carried_radius);
      const auto current_facing = core::normalized_or(body->facing, {1, 0}, 1e-9);
      std::optional<core::Vec2> chosen_facing;
      const auto initial_pos = origin + current_facing * offset;
      if (wall_clear(initial_pos) && min_player_distance(initial_pos) >= required_clearance) {
        chosen_facing = current_facing;
      } else {
        double best_dist = -1.0;
        std::optional<core::Vec2> fallback_facing;
        double fallback_dist = -1.0;
        for (int step = 0; step < 36; ++step) {
          const double angle = tau * static_cast<double>(step) / 36.0;
          const core::Vec2 dir{std::cos(angle), std::sin(angle)};
          const auto candidate = origin + dir * offset;
          if (!wall_clear(candidate)) continue;
          const double dist = min_player_distance(candidate);
          if (dist >= required_clearance) {
            if (dist > best_dist) {
              best_dist = dist;
              chosen_facing = dir;
            }
          } else if (!natural && dist > fallback_dist) {
            fallback_dist = dist;
            fallback_facing = dir;
          }
        }
        if (!chosen_facing && fallback_facing) {
          chosen_facing = fallback_facing;
        }
      }
      if (chosen_facing) {
        body->facing = *chosen_facing;
        const auto attached_position = origin + (*chosen_facing) * offset;
        const auto carried =
            spawn_mob_with_radius(value.carry_mob, mob.rarity, attached_position, carried_radius);
        body = store_.find(entity);
        if (carried.valid() && body) {
          announce_spawn(value.carry_mob, mob.rarity);
          auto& carried_brain = mob_brains_[carried];
          carried_brain.behavior = &catalog_->mob_behavior(value.carry_mob);
          carried_brain.carrier = entity;
          carried_brain.attach_angle = 0;
          carried_brain.summon_timer =
              elapsed_ + carried_brain.behavior->mechanic("flySpawnIntervalSeconds", 10);
          brain.carrying = carried;
          auto& carried_profile = profiles_.at(carried);
          carried_profile.spawn_root = mob.spawn_root.valid() ? mob.spawn_root : entity;
          carried_profile.projectile_attached = true;
          carried_profile.projectile_source = entity;
          carried_profile.projectile_offset = {offset, 0};
          targets.refresh(carried);
          record(event::CarryAcquired{}, carried, life, origin);
        }
      }
    }

    // Carried mobs ride on their carrier (Silverfish + Garbage).
    if (brain.carrier.valid()) {
      const auto* carrier = store_.find(brain.carrier);
      if (carrier == nullptr || !carrier->alive) {
        brain.carrier = {};
        brain.constrained_carrier = {};
        mob.projectile_attached = false;
        mob.projectile_source = {};
        mob.projectile_offset = {};
      } else {
        const double offset = mob.radius + profile(carrier->id)->radius;
        if (!mob.projectile_attached || mob.projectile_source != brain.carrier) {
          mob.projectile_attached = true;
          mob.projectile_source = brain.carrier;
          mob.projectile_offset = {offset, 0};
        }
        mob.knockback = {};
        carried_attacks.emplace_back(entity, mob_dt);
        continue;
      }
    }
    if (mob.mob == Mob::gambler || mob.mob == Mob::ghost) update_npc_equipment(entity, mob_dt);
    if (mob.status.shocked(elapsed_)) {
      brain.movement_velocity = {};
      continue;
    }

    const auto previous_target = brain.target;
    const auto* target = select_mob_target(candidates, entity, mob, brain, body, mob_dt);
    if (mob.mob == Mob::starfish && target && brain.defensive && !was_defensive) {
      // Ocean-2 521960, 522115: the retreat starts with a single impulse
      // against the pursuit velocity, then continues under the flee drive.
      const auto away = core::normalized_or(body->position - target->position, body->facing, 1e-9);
      brain.movement_velocity += away * (value.mechanic("dashImpulseSpeed") *
                                         mob.status.movement_scale(elapsed_));
    }
    if (previous_target != brain.target) {
      brain.strafe_until = 0;
      if (target && mob.mob == Mob::jellyfish) {
        brain.strafe_direction = rng_.unit(core::RngStream::ecology) < .5 ? -1 : 1;
      }
      if (mob.mob == Mob::crab) {
        brain.dash_until = 0;
        brain.dash_cooldown = elapsed_ + 2;
      }
      if (mob.mob == Mob::mantis || mob.mob == Mob::wasp_mecha || mob.mob == Mob::scorpion) {
        brain.shot_release_at = brain.shot_recovery_until = 0;
        brain.burst_shots = 0;
      }
    }
    move_mob(candidates, entity, mob, brain, body, target, mob_dt);
  }
  for (const auto& layer : segments) {
    for (const auto entity : layer) {
      auto& brain = mob_brains_[entity];
      auto& mob = profiles_.at(entity);
      move_mob(candidates, entity, mob, brain, store_.find(entity), nullptr, dt);
    }
  }
  // Keep attached Garbage hitboxes synchronized with their carriers while
  // preventing them from clipping into or crossing map walls.
  for (const auto& [entity, brain] : mob_brains_) {
    if (!brain.carrier.valid()) {
      continue;
    }
    constrain_carried_mob(brain.carrier, entity, &targets);
  }
  for (const auto& [entity, mob_dt] : carried_attacks) {
    auto* mob = profile(entity);
    auto* brain = mob_brains_.find(entity);
    if (mob && brain && mob->health > 0 && brain->carrier.valid()) {
      update_mob_attack(entity, *mob, *brain, mob_dt);
    }
  }
  for (auto& [entity, brain] : mob_brains_) {
    auto* mob = profile(entity);
    if (mob && mob->mob == Mob::mecha_flower && mob->health > 0) {
      update_mecha_cogwheels(entity, *mob, brain, dt);
    }
  }
}

void WorldInstance::constrain_carried_mob(core::EntityId carrier_id, core::EntityId carried_id,
                                          EntityQuery* query) {
  auto* carrier = store_.find(carrier_id);
  auto* carried = store_.find(carried_id);
  auto* carrier_value = profile(carrier_id);
  auto* carried_value = profile(carried_id);
  if (!carrier || !carried || !carrier_value || !carried_value ||
      !carrier->alive || !carried->alive) {
    return;
  }
  auto* carried_brain = mob_brains_.find(carried_id);
  if (carried_brain && carried_brain->constrained_carrier == carrier_id &&
      carried_brain->constrained_carrier_pos == carrier->position &&
      carried_brain->constrained_carrier_facing == carrier->facing &&
      carried_brain->constrained_carried_pos == carried->position) {
    return;
  }
  const auto record_constrained = [&] {
    if (carried_brain) {
      carried_brain->constrained_carrier = carrier_id;
      carried_brain->constrained_carrier_pos = carrier->position;
      carried_brain->constrained_carrier_facing = carrier->facing;
      carried_brain->constrained_carried_pos = carried->position;
    }
  };
  const double offset = carried_value->radius + carrier_value->radius;
  const double link_radius = std::min(carrier_value->radius, carried_value->radius);
  const auto facing = core::normalized_or(carrier->facing, {1, 0}, 1e-9);
  const auto is_clear = [&](core::Vec2 base, core::Vec2 dir) {
    const auto target = base + dir * offset;
    return target.finite() && !map_->mob_blocked(target, carried_value->radius) &&
           map_->mob_path_clear(base, target, link_radius);
  };
  const auto refresh_both = [&] {
    if (query) {
      query->refresh(carrier_id);
      query->refresh(carried_id);
    } else {
      refresh_entity_query(carrier_id);
      refresh_entity_query(carried_id);
    }
  };
  const auto desired = carrier->position + facing * offset;
  if (is_clear(carrier->position, facing)) {
    carried_value->projectile_offset = {offset, 0};
    if (carried->position != desired) {
      carried->position = desired;
      if (query) query->refresh(carried_id);
      else refresh_entity_query(carried_id);
    }
    record_constrained();
    return;
  }
  // Push the carrier away from the blocking wall so the carried body clears it cleanly.
  // Use the carried body's previous valid position when available so a larger
  // carried radius does not falsely report carrier->position as blocked.
  const bool prev_carried_clear = !map_->mob_blocked(carried->position, carried_value->radius);
  core::Vec2 push_delta{};
  if (prev_carried_clear) {
    const auto resolved_carried = map_->resolve_mob_move(
        carried->position, desired - carried->position, carried_value->radius);
    push_delta = resolved_carried - desired;
  } else {
    const auto blocked_end = map_->resolve_mob_move(carrier->position, facing * offset, link_radius);
    push_delta = blocked_end - desired;
  }
  core::Vec2 shifted =
      map_->resolve_mob_move(carrier->position, push_delta, carrier_value->radius);
  if (is_clear(shifted, facing)) {
    carrier->position = shifted;
    carried->position = shifted + facing * offset;
    carried_value->projectile_offset = {offset, 0};
    refresh_both();
    record_constrained();
    return;
  }
  // Also try backing the carrier straight away from the facing wall.
  for (const double back_scale : {0.25, 0.5, 0.75, 1.0}) {
    const auto backed = map_->resolve_mob_move(
        carrier->position, facing * (-offset * back_scale), carrier_value->radius);
    if (is_clear(backed, facing)) {
      carrier->position = backed;
      carried->position = backed + facing * offset;
      carried_value->projectile_offset = {offset, 0};
      refresh_both();
      record_constrained();
      return;
    }
  }
  // If backed into a wall/corner, rotate the carrier to the nearest wall-free heading.
  const bool try_original_base = (shifted - carrier->position).squared_length() > 1e-4;
  const std::array<core::Vec2, 2> bases{shifted, carrier->position};
  const std::size_t base_count = try_original_base ? 2u : 1u;
  for (std::size_t b = 0; b < base_count; ++b) {
    const auto base = bases[b];
    for (int step = 1; step <= 12; ++step) {
      const double delta = (tau / 24.0) * static_cast<double>(step);
      for (const double sign : {1.0, -1.0}) {
        const auto dir = core::rotate(facing, delta * sign);
        if (is_clear(base, dir)) {
          carrier->position = base;
          carrier->facing = dir;
          carried->position = base + dir * offset;
          carried_value->projectile_offset = {offset, 0};
          refresh_both();
          record_constrained();
          return;
        }
      }
    }
  }
  // Narrow pocket fallback: clamp the carried body strictly outside walls.
  carrier->position = shifted;
  core::Vec2 clamped = map_->resolve_mob_move(shifted, facing * offset, link_radius);
  if (map_->mob_blocked(clamped, carried_value->radius)) {
    if (prev_carried_clear) {
      clamped = map_->resolve_mob_move(carried->position, shifted - carried->position,
                                       carried_value->radius);
    } else if (!map_->mob_blocked(shifted, carried_value->radius)) {
      clamped = shifted;
    }
  }
  const auto delta = clamped - shifted;
  const double clamped_len = delta.length();
  if (clamped_len > 1e-6) {
    carrier->facing = delta * (1.0 / clamped_len);
  }
  carried->position = clamped;
  carried_value->projectile_offset = {clamped_len, 0};
  refresh_both();
  record_constrained();
}

}  // namespace florr::world

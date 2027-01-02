#include "world/combat/health_pass.hpp"

#include "world/combat/damage.hpp"

#include <algorithm>
#include <cmath>

namespace florr::world {

void WorldInstance::apply_damage(const DamageEvent& event) {
  if (!event.target.valid()) {
    return;
  }
  pending_health_.push_back(event);
}

void WorldInstance::apply_health_changes() {
  std::optional<EntityQuery> targets;
  if (!entity_query_) {
    targets.emplace(*this);
  }
  std::vector<HealthPass::Recipient> recipients;
  while (!pending_health_.empty()) {
    auto changes = std::exchange(pending_health_, {});
    HealthPass(*this).resolve(changes, recipients);
  }
  for_each_profile_of_kind(EntityKind::mob, [&](core::EntityId id, EntityProfile& segment) {
    (void)id;
    if (!segment.health_owner.valid()) return;
    if (const auto* head = profile(segment.health_owner)) {
      segment.health = head->health;
      segment.max_health = head->max_health;
      segment.status = head->status;
    }
  });
}

void WorldInstance::HealthPass::resolve(std::span<DamageEvent> changes,
                                        std::vector<Recipient>& recipients) {
  collect_connections(changes);
  // A split has one immutable payload and many recipients. Append ordinary
  // hits to that same buffer; the source index restores enqueue order on ties.
  bool contacts = false;
  for (std::size_t i = 0; i < changes.size(); ++i) {
    auto& change = changes[i];
    if (change.psionic_shared) continue;
    if (change.contact_petal.valid()) {
      contacts = true;
      if (const auto* part = world.profile(change.target); part && part->health_owner.valid()) {
        change.target = part->health_owner;
      }
    } else {
      recipients.push_back({change.target, i});
    }
  }
  for (auto& item : recipients) {
    if (const auto* part = world.profile(item.target); part && part->health_owner.valid()) {
      item.target = part->health_owner;
    }
  }
  std::stable_sort(recipients.begin(), recipients.end(), [&](const auto& a, const auto& b) {
    if (a.target != b.target) return a.target < b.target;
    const auto& left = changes[a.source];
    const auto& right = changes[b.source];
    if (left.attacker != right.attacker) return left.attacker < right.attacker;
    if (left.amount != right.amount) return left.amount < right.amount;
    return a.source < b.source;
  });
  for (const auto& item : recipients) {
    auto hit = changes[item.source];
    hit.target = item.target;
    apply(hit);
  }
  // Contact exchanges stay in discovery order: each retaliation precedes
  // the next outgoing hit, which may no longer have a living source.
  if (contacts) {
    for (auto& change : changes) {
      if (change.contact_petal.valid() && begin_contact(change)) apply(change);
    }
  }
  // Chains and Fang heals may have queued hits during this pass. They
  // precede deferred effects even for equal sort keys.
  auto& pending = world.pending_health_;
  if (pending.empty()) {
    pending.swap(followups);
  } else {
    for (auto& share : shares) share.source += pending.size();
    pending.insert(pending.end(), followups.begin(), followups.end());
  }
  recipients = std::move(shares);
}

void WorldInstance::HealthPass::apply(DamageEvent& change) {
  auto* body = world.store_.find(change.target);
  auto* victim = world.profile(change.target);
  if (body && body->alive && victim && std::isfinite(change.amount)) {
    resolve_hit({change, *body, *victim});
  }
}

bool WorldInstance::HealthPass::begin_contact(DamageEvent& change) {
  const auto* petal = world.profile(change.contact_petal);
  const auto* mob = world.profile(change.contact_mob);
  if (mob && mob->health_owner.valid()) {
    mob = world.profile(mob->health_owner);
  }
  if (change.attacker == change.contact_petal) {
    contact_exchange_active = petal && petal->health > 0 && mob && mob->health > 0;
    if (!contact_exchange_active) {
      return false;
    }
    // Both sides exchange their pre-hit damage, even in the round that kills
    // the target. A persistent Pearl's next round uses its remaining HP.
    contact_retaliation_scale = contact_damage(*mob, 1);
    change.amount = -contact_damage(*petal, -change.amount);
    if (petal->petal == Petal::dice && petal->owner_life.valid()) {
      const double chance =
          std::clamp(0.05 + 0.04 * world.player_stats(petal->owner_life).luck, 0.0, 1.0);
      if (world.rng_.unit(core::RngStream::effects) < chance) {
        change.amount *= 35;
        world.record(event::DiceCritical{-change.amount},
                     change.attacker, petal->owner_life, world.store_.find(change.attacker)->position);
      }
    }
  } else if (!contact_exchange_active || !petal || petal->health <= 0 || !mob) {
    return false;
  } else {
    change.amount *= contact_retaliation_scale;
  }
  return true;
}

void WorldInstance::HealthPass::resolve_hit(Hit hit) {
  auto [change, body, victim] = hit;
  if (victim.kind == EntityKind::npc) return;
  // Death is settled after all hits, including queued healing and lifesteal.
  // Only a rescue or respawn may restore a flower after a lethal hit.
  if (victim.kind == EntityKind::player &&
      (victim.health <= 0 || victim.status.undead(world.elapsed_))) {
    return;
  }
  if (victim.kind == EntityKind::player && change.amount < 0 &&
      world.is_admin_invulnerable(victim.owner)) {
    return;
  }
  if (victim.kind == EntityKind::mob &&
      ((victim.mob == Mob::tomb && victim.health <= 0) ||
       (change.amount > 0 && (victim.status.undead(world.elapsed_) ||
                              (victim.health <= 0 && victim.status.undead_duration > 0))))) {
    return;
  }
  // Entry and transfer discard the provisional shells before the first reload.
  if (change.cause == DamageCause::blood_stinger_spawn && !world.profile(change.attacker)) {
    return;
  }
  if (change.amount <= 0 && change.kind == DamageKind::physical && !change.psionic_shared) {
    const auto* source = world.profile(change.attacker);
    if (source && source->kind == EntityKind::petal && source->petal == Petal::privet) {
      // Resolve at contact time, using only the Privet owner's own active poison
      // DPS on this victim so multi-player boss poison cannot multiply Privet burst.
      double dps = 0.0;
      if (victim.status.poisoned(world.elapsed_)) {
        if (victim.status.poison_effects.empty()) {
          dps = victim.status.poison_dps;
        } else {
          const auto root_owner =
              change.owner.valid() ? world.owner_account(change.owner) : core::AccountId{};
          for (const auto& effect : victim.status.poison_effects) {
            if (effect.until <= world.elapsed_) continue;
            if (root_owner.valid() && effect.owner == root_owner) {
              dps = std::max(dps, effect.dps);
            }
          }
        }
      }
      change.amount = -dps * rarity_attribute(
          world.definition_for_rarity(Petal::privet, source->rarity), "extra_poison", 0.2);
      change.kind = DamageKind::poison;
      change.cause = DamageCause::privet;
    }
  }
  if (change.amount <= 0 && change.kind == DamageKind::physical && !change.psionic_shared) {
    const auto* source = world.profile(change.attacker);
    if (source && source->kind == EntityKind::petal && source->petal == Petal::claw) {
      // Evaluate each exchange against the victim's current HP, after the
      // preceding exchange. Only ordinary damage scales with petal durability.
      const bool flower = victim.kind == EntityKind::player || victim.mob == Mob::mecha_flower ||
                          victim.mob == Mob::gambler;
      const double scale = flower ? 0.5 : 1;
      change.amount *= scale;
      if (victim.health > victim.max_health * 0.8) {
        change.amount -=
            rarity_attribute(world.definition_for_rarity(Petal::claw, source->rarity),
                             "extra_damage", 0) * scale;
      }
    }
  }
  const auto multiplier = hit_multiplier(hit);
  if (!multiplier) {
    return;
  }
  if (change.amount > 0) {
    heal(hit);
    return;
  }
  split_damage(hit);
  double amount = -change.amount * multiplier.value();
  if (change.cause == DamageCause::body_contact) {
    if (const auto* source = world.profile(change.attacker);
        source && source->kind == EntityKind::player && source->status.undead(world.elapsed_)) {
      amount *= 0.25;
    }
  }
  TalentEffects source_talents;
  const bool scales_poison = change.kind == DamageKind::poison &&
      change.cause != DamageCause::poison && change.cause != DamageCause::privet;
  if (scales_poison || change.poison_dps > 0) {
    if (const auto* owner = world.players_.find_life(change.attacker_life)) {
      source_talents = world.talent_stats(owner->account);
    }
    if (scales_poison) {
      if (change.cause == DamageCause::radiation) {
        // Concentrated Poison only accelerates duration-based poison; Uranium
        // radiation has no duration penalty so it scales only with Poison Damage.
        amount *= source_talents.poison_damage;
      } else {
        amount *= source_talents.poison;
      }
    }
  }
  if (victim.kind == EntityKind::player) {
    amount = mitigate_player_hit(hit, amount);
  }
  if (victim.kind == EntityKind::petal && victim.petal == Petal::glass) {
    // Glass never loses health while it is out; it only expires on reload.
    world.record(event::DamageBlocked{event::DamageBlocked::Reason::glass, 0,
                   {change.attacker, change.owner, change.attacker_life}},
                 body.id, body.life, body.position);
    return;
  }
  amount = apply_resistance(hit, amount);
  if (victim.kind == EntityKind::player) {
    amount = absorb_with_petals(hit, amount);
  }
  const double hit_damage = amount;
  const double before_vamp_pool = victim.health + victim.status.shield;
  bool digger_attack = false;
  if (victim.kind == EntityKind::mob && amount > 0) {
    const auto* attacker = world.profile(change.attacker);
    if (attacker && attacker->mob == Mob::digger && attacker->kind == EntityKind::mob &&
        attacker->health > 0) {
      const auto* source = world.store_.find(change.attacker);
      digger_attack = source && source->alive;
    }
    provoke_mob(hit, digger_attack);
  } else if (victim.kind == EntityKind::petal && victim.hostile &&
             victim.projectile_source.valid() && amount > 0) {
    if (auto* parent_body = world.store_.find(victim.projectile_source);
        parent_body && parent_body->alive) {
      if (auto* parent = world.profile(victim.projectile_source);
          parent && parent->kind == EntityKind::mob && parent->mob == Mob::ghost &&
          parent->health > 0) {
        provoke_mob({change, *parent_body, *parent}, false);
      }
    }
  }
  if (victim.status.shield > 0 && amount > 0) {
    const double absorbed = std::min(victim.status.shield, amount);
    victim.status.shield -= absorbed;
    victim.status.shield = std::max(0.0, victim.status.shield);
    const auto shown_damage =
        absorbed == amount && change.cause != DamageCause::sponge_repayment ? hit_damage : 0;
    world.record(event::ShieldAbsorb{absorbed,
                     {{change.attacker, change.owner, change.attacker_life},
                      change.cause, change.kind, shown_damage}},
                 body.id, body.life, body.position);
    amount -= absorbed;
  }
  if (change.cause == DamageCause::blood_stinger_spawn) {
    // Shields and damage absorbers pay first. The remaining cost cannot kill
    // the flower or consume Second Chance, even when several copies spawn.
    amount = std::min(amount, std::max(0.0, victim.health - 1.0));
  }
  if (amount <= 0 && change.poison_dps <= 0 && change.armor_debuff == 0 &&
      change.heal_reduction == 0 && std::abs(change.slow_factor - 1) < 1e-9 &&
      change.knockback <= 0 && (change.chain <= 0 || change.chain_damage <= 0)) {
    return;
  }
  apply_statuses(hit, source_talents);
  if (amount > 0) {
    commit_damage(hit, amount, digger_attack, hit_damage);
  }
  if (hit_damage > 0 && change.attacker_life.valid() &&
      !is_npc(victim.map_object) &&
      (victim.kind == EntityKind::mob || victim.kind == EntityKind::player) &&
      body.life != change.attacker_life &&
      (!change.owner.valid() || change.owner != victim.owner) &&
      !change.psionic_shared &&
      change.cause != DamageCause::sponge_repayment &&
      change.cause != DamageCause::blood_stinger_spawn) {
    if (const auto* attacker_player = world.players_.find_life(change.attacker_life)) {
      const auto attacker_talents = world.talent_stats(attacker_player->account);
      if (attacker_talents.vampirism_ratio > 0.0 && attacker_talents.vampirism_cap_per_sec > 0.0) {
        if (const auto* attacker_flower = world.profile(attacker_player->body);
            attacker_flower && attacker_player->phase == sim::PlayerPhase::alive &&
            attacker_flower->health > 0 && !attacker_flower->status.undead(world.elapsed_)) {
          const double actual_dealt = std::min(hit_damage, std::max(0.0, before_vamp_pool));
          if (actual_dealt > 0.0) {
            const double max_per_sec =
                attacker_flower->max_health * attacker_talents.vampirism_cap_per_sec;
            auto& bucket = world.vampirism_buckets_[change.attacker_life];
            const double dt_since = std::max(0.0, world.elapsed_ - bucket.last_time);
            bucket.used = std::max(0.0, bucket.used - max_per_sec * dt_since);
            bucket.last_time = world.elapsed_;
            const double available = std::max(0.0, max_per_sec - bucket.used);
            const double raw_heal =
                std::min(actual_dealt * attacker_talents.vampirism_ratio, available);
            if (raw_heal > 0.0) {
              bucket.used += raw_heal;
              world.apply_vampirism_heal(change.attacker_life, raw_heal,
                                         attacker_talents.vampirism_shield_cap, body.id);
            }
          }
        }
      }
    }
  }
  // Electricity is a separate payload, even when Fly evades physical contact.
  if (change.chain > 0 && change.chain_damage > 0) {
    world.spawn_lightning(change.attacker, change.owner, change.attacker_life, body.position,
                          change.chain_damage, change.chain, 260, 0.3);
  }
}

void WorldInstance::apply_vampirism_heal(core::LifeId life, double raw_heal,
                                         double shield_cap_ratio, core::EntityId source_entity) {
  if (raw_heal <= 0.0 || !life.valid()) return;
  const auto* player = players_.find_life(life);
  if (!player || player->phase != sim::PlayerPhase::alive) return;
  auto* body = store_.find(player->body);
  auto* flower = profile(player->body);
  if (!body || !body->alive || !flower || flower->health <= 0 ||
      flower->status.undead(elapsed_)) {
    return;
  }
  const double effective_heal =
      raw_heal * std::clamp(1.0 - flower->status.heal_reduction, 0.0, 1.0);
  if (effective_heal <= 0.0) return;
  const double before = flower->health;
  flower->health = std::clamp(before + effective_heal, 0.0, flower->max_health);
  const double applied = flower->health - before;
  if (applied > 0.0) {
    record(event::HealthChange{applied, {{source_entity, player->account, life},
                                         DamageCause::lifesteal}},
           body->id, body->life, body->position);
  }
  const double overheal = effective_heal - applied;
  if (overheal > 0.0 && shield_cap_ratio > 0.0) {
    const double shield_cap = flower->max_health * shield_cap_ratio;
    if (flower->status.shield < shield_cap) {
      const double next_shield = std::min(shield_cap, flower->status.shield + overheal);
      const double granted = next_shield - flower->status.shield;
      if (granted > 0.0) {
        flower->status.shield = next_shield;
        flower->status.shield_max = std::max(flower->status.shield_max, next_shield);
        record(event::ShieldGrant{granted, {source_entity, player->account, life}},
               body->id, body->life, body->position);
      }
    }
  }
}

void WorldInstance::HealthPass::heal(Hit hit) {
  auto [change, body, victim] = hit;
  const double heal = change.amount * std::clamp(1.0 - victim.status.heal_reduction, 0.0, 1.0);
  const double before = victim.health;
  victim.health = std::clamp(before + heal, 0.0, victim.max_health);
  const double applied_heal = victim.health - before;
  if (victim.mob == Mob::starfish && victim.health >= victim.max_health) {
    if (auto* brain = world.mob_brains_.find(body.id)) {
      brain->defensive = false;
    }
  }
  if (applied_heal > 0) {
    world.record(event::HealthChange{applied_heal,
                   {{change.attacker, change.owner, change.attacker_life}, change.cause}},
                 body.id, body.life, body.position);
  }
  const auto life_stats = world.stats_.find(body.life);
  if (life_stats != world.stats_.end() && life_stats->second.shield_conversion > 0) {
    const double overheal = heal - applied_heal;
    if (overheal > 0) {
      const double granted = overheal * life_stats->second.shield_conversion;
      victim.status.shield = std::min(victim.max_health, victim.status.shield + granted);
      victim.status.shield_max = std::max(victim.status.shield_max, victim.status.shield);
      world.record(event::ShieldGrant{granted, {change.attacker, change.owner, change.attacker_life}},
                   body.id, body.life, body.position);
    }
  }
}

void WorldInstance::HealthPass::collect_connections(std::span<const DamageEvent> changes) {
  if (std::ranges::all_of(changes, [](const auto& change) {
        return change.psionic_shared || change.amount > 0;
      })) return;
  std::vector<core::LifeId> relic_auras;
  if (std::ranges::any_of(changes, [](const auto& change) {
        return change.amount < 0 && !change.psionic_shared;
      })) {
    for (const auto& slot : world.petal_slots_) {
      if (slot.kind != Petal::relic || !world.petal_enabled(slot) ||
          world.petals_disabled(slot.owner_life, slot.kind)) {
        continue;
      }
      psionic_players.insert(slot.owner_life);
      if (slot.rarity >= Rarity::eternal) {
        relic_auras.push_back(slot.owner_life);
      }
    }
  }
  for (const auto aura_life : relic_auras) {
    const auto* source = world.players_.find_life(aura_life);
    const auto* source_body = source ? world.store_.find(source->body) : nullptr;
    const auto* source_profile = source ? world.profile(source->body) : nullptr;
    if (!source_body || !source_profile || source_profile->health <= 0) {
      continue;
    }
    for (const auto& [account, player] : world.players_.present()) {
      (void)account;
      if (player.phase != sim::PlayerPhase::alive || psionic_players.contains(player.life)) continue;
      const auto* body = world.store_.find(player.body);
      const auto* candidate = world.profile(player.body);
      if (body && candidate && candidate->health > 0 &&
          (body->position - source_body->position).squared_length() <= 2000 * 2000 &&
          interactions.shares_damage(*source_profile, *candidate)) {
        psionic_players.insert(player.life);
      }
    }
    if (psionic_players.size() == world.players_.present().size()) break;
  }
  // Wild termites never connect to owned bodies. Keep the smaller owned
  // group in the same slot order as the spatial query. HP stays live.
  members.reserve(psionic_players.size() + world.friendly_psionic_mobs_.size());
  for (const auto life : psionic_players) {
    if (const auto* player = world.players_.find_life(life)) {
      const bool ordinary = interactions.allows_team_healing() && !interactions.corrupted(life);
      members.push_back({player->body, ordinary});
    }
  }
  for (const auto id : world.friendly_psionic_mobs_) {
    members.push_back({id, false});
  }
  std::ranges::sort(members, {}, &Member::id);
}

bool WorldInstance::HealthPass::connected(const EntityProfile& candidate) const {
  return candidate.kind == EntityKind::mob ? is_psionic_mob(candidate.mob)
                                           : candidate.kind == EntityKind::player &&
                                                 psionic_players.contains(candidate.owner_life);
}

void WorldInstance::HealthPass::split_damage(Hit hit) {
  auto [change, body, victim] = hit;
  // Connection transfers damage, not the hit's debuffs or a second chain.
  // Split before each recipient's armor, Sponge and other absorption. The
  // explicit marker prevents cycles even when several wearers overlap.
  if (change.amount < 0 && !change.psionic_shared && connected(victim) &&
      change.cause != DamageCause::sponge_repayment && change.cause != DamageCause::sponge_destroyed &&
      change.cause != DamageCause::salt_reflect) {
    const double radius = victim.kind == EntityKind::mob
                              ? world.behavior(victim.mob).mechanic("psionicRadius", 2000)
                              : 2000;
    const auto first = shares.size();
    if (victim.owner.valid()) {
      const bool ordinary = victim.kind == EntityKind::player && interactions.allows_team_healing() &&
                            !interactions.corrupted(body.life);
      for (const auto& member : members) {
        if (member.id == body.id) continue;
        const auto* other = world.store_.find(member.id);
        if (!other || !other->alive ||
            (other->position - body.position).squared_length() > radius * radius) continue;
        const auto* candidate = world.profile(member.id);
        if (!candidate || candidate->health <= 0) continue;
        if (!(ordinary && member.ordinary) && !interactions.shares_damage(victim, *candidate)) {
          continue;
        }
        shares.push_back({member.id, followups.size()});
      }
    } else {
      world.entity_query_->index().query_if(core::aabb_around(body.position, radius),
                                             psionic_candidates, [&](std::size_t slot) {
        if (!world.profile_slot_is_kind(slot, EntityKind::mob)) return false;
        const auto* entry = world.profiles_.find_slot(slot);
        return entry && !entry->second.owner.valid() && entry->second.kind == EntityKind::mob &&
               is_psionic_mob(entry->second.mob) && entry->second.health > 0;
      });
      for (const auto slot : psionic_candidates) {
        const auto* other = world.store_.find_slot(slot);
        if (other && other->alive && other->id != body.id &&
            (other->position - body.position).squared_length() <= radius * radius) {
          shares.push_back({other->id, followups.size()});
        }
      }
    }
    if (shares.size() != first) {
      change.amount /= static_cast<double>(shares.size() - first + 1);
      auto& split = followups.emplace_back();
      split.attacker = change.attacker;
      split.owner = change.owner;
      split.attacker_life = change.attacker_life;
      split.amount = change.amount;
      split.kind = change.kind;
      split.cause = change.cause;
      split.armor_pierce = change.armor_pierce;
      split.lifesteal = change.lifesteal;
      split.interval_seconds = change.interval_seconds;
      split.interval_start = change.interval_start;
      split.pvp_body_petal = change.pvp_body_petal;
      split.psionic_shared = true;
      world.record(event::PsionicSplit{-change.amount,
                     {change.attacker, change.owner, change.attacker_life}},
                   body.id, body.life, body.position);
    }
  }
}

}  // namespace florr::world

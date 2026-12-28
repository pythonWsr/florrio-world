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
  for (auto& [id, segment] : profiles_) {
    (void)id;
    if (!segment.health_owner.valid()) continue;
    if (const auto* head = profile(segment.health_owner)) {
      segment.health = head->health;
      segment.max_health = head->max_health;
      segment.status = head->status;
    }
  }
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
      // Resolve at contact time, after segment redirection and preceding poison hits.
      const double dps = victim.status.poisoned(world.elapsed_) ? victim.status.poison_dps : 0;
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
    if (scales_poison) amount *= source_talents.poison;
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
  bool digger_attack = false;
  if (victim.kind == EntityKind::mob && amount > 0) {
    const auto* attacker = world.profile(change.attacker);
    if (attacker && attacker->mob == Mob::digger && attacker->kind == EntityKind::mob &&
        attacker->health > 0) {
      const auto* source = world.store_.find(change.attacker);
      digger_attack = source && source->alive;
    }
    provoke_mob(hit, digger_attack);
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
  // Electricity is a separate payload, even when Fly evades physical contact.
  if (change.chain > 0 && change.chain_damage > 0) {
    world.spawn_lightning(change.attacker, change.owner, change.attacker_life, body.position,
                          change.chain_damage, change.chain, 260, 0.3);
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
  if (std::ranges::any_of(changes, [](const auto& change) {
        return change.amount < 0 && !change.psionic_shared;
      })) {
    for (const auto& slot : world.petal_slots_) {
      if (slot.kind != Petal::relic || slot.rarity == Rarity::unique ||
          !world.petal_enabled(slot) || world.petals_disabled(slot.owner_life, slot.kind)) {
        continue;
      }
      // Common through Eternal Relics keep their normal wearer/owned-psionic
      // connection. Eternal no longer expands that connection to nearby
      // ordinary players; Unique Relic is intentionally excluded above.
      psionic_players.insert(slot.owner_life);
    }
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

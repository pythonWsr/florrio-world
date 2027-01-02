#include "world/world_instance.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace core = florr::core;
namespace w = florr::world;
namespace sim = florr::sim;
namespace {
void check(bool value, const char* message) {
  if (!value) {
    throw std::runtime_error(message);
  }
}
bool near(double a, double b) {
  return std::abs(a - b) < 1e-7;
}
std::shared_ptr<const w::WorldCatalog> catalog() {
  static const auto value = std::make_shared<const w::WorldCatalog>(
      w::WorldCatalog::load(std::string(WORLD_SOURCE_ROOT) + "/data/catalog/catalog.json"));
  return value;
}
std::unique_ptr<w::WorldInstance> make_world(w::TalentSet talents = {}, w::Loadout loadout = {}) {
  auto value = std::make_unique<w::WorldInstance>(
      core::WorldInstanceId(61),
      w::GardenMap::load(std::string(WORLD_SOURCE_ROOT) + "/data/maps/world/garden.compiled.json"), 73,
      catalog());
  value->enqueue_talents(core::AccountId(1), talents);
  value->enqueue_loadout(core::AccountId(1), loadout);
  value->enqueue_join(core::AccountId(1), core::ConnectionId(1));
  value->enqueue_fixture("empty");
  value->step(.05);
  value->profile(value->players().find_account(core::AccountId(1))->body)
      ->status.invulnerable_until = 0;
  return value;
}
const sim::PlayerRecord& player(const w::WorldInstance& value) {
  return *value.players().find_account(core::AccountId(1));
}
void steps(w::WorldInstance& value, unsigned count) {
  while (count--) {
    value.step(.05);
  }
}
void definitions_and_effects() {
  check(w::talent_definitions().size() == 111, "all 96 native and 15 custom nodes are available");
  check(!w::talent_definition(0), "sentinel zero slot stays absent");
  for (std::uint32_t id : {1u, 2u, 3u, 4u, 5u, 6u, 20u, 21u, 41u, 42u, 43u, 44u, 45u, 46u, 89u}) {
    check(w::talent_definition(id) != nullptr, "all 15 custom talent IDs are defined");
  }
  w::TalentSet all;
  for (const auto& node : w::talent_definitions()) {
    check(all.insert(node.id).second, "talent IDs are unique");
    for (const auto dependency : node.deps) {
      check(w::talent_definition(dependency), "every prerequisite is current");
    }
  }
  const auto effect = w::talent_effects(all);
  check(effect.slots == 10 && effect.duplicator == 4, "all slot and duplicator ranks apply");
  check(near(effect.health, 10.6) && near(effect.body_damage, std::pow(1.38, 8)),
        "WASM health and sharp edge multipliers apply");
  check(near(effect.poison, 1.5625 * 1.2) && near(effect.poison_duration, 1 / 1.2),
        "all nine poison nodes and concentration combine independently of ID order");
  check(near(effect.rotation, 5.5) && near(effect.reach, 150) && effect.vision == 1 &&
            effect.pickup == 1000,
        "range and vision effects use client values");
  check(near(effect.second_chance_seconds, 1.5) && effect.second_chance_cooldown == 30,
        "upgraded second chance replaces first rank values");
  check(near(effect.medic, 4.0455577357079076) && near(effect.summoner, effect.medic),
        "eternal medic and summoner use exported values");
  check(near(effect.speed_multiplier, 1.20 * 0.85),
        "swiftness and immovable speed multipliers compose multiplicatively");
  check(near(effect.mob_mass_multiplier, 80.0) && near(effect.knockback_resistance, 0.85),
        "immovable tier 3 grants 80x mob mass and 85% knockback resistance");
  check(near(effect.xp_multiplier, 2.0), "wisdom tier 4 doubles mob kill XP");
  check(near(effect.craft_save_chance, 0.50), "craftsmanship tier 2 grants 50% save chance");
  check(near(effect.vampirism_ratio, 0.006) && near(effect.vampirism_cap_per_sec, 0.18) &&
            near(effect.vampirism_kill_heal, 0.05) && near(effect.vampirism_shield_cap, 0.20),
        "vampirism tier 2 sets lifesteal, cap, kill siphon, and overheal shield cap");
  const auto vamp1 = w::talent_effects({40, 46});
  check(near(vamp1.vampirism_ratio, 0.003) && near(vamp1.vampirism_cap_per_sec, 0.10) &&
            near(vamp1.vampirism_kill_heal, 0.0) && near(vamp1.vampirism_shield_cap, 0.0),
        "vampirism tier 1 enables lifesteal only without kill siphon or shield");
  const auto swift1 = w::talent_effects({1});
  const auto imm1 = w::talent_effects({5});
  const auto wis2 = w::talent_effects({11, 21, 41});
  const auto craft1 = w::talent_effects({96, 44});
  check(near(swift1.speed_multiplier, 1.05) && near(imm1.mob_mass_multiplier, 5.0) &&
            near(imm1.knockback_resistance, 0.30) && near(imm1.speed_multiplier, 0.95) &&
            near(wis2.xp_multiplier, 1.50) && near(craft1.craft_save_chance, 0.25),
        "lower custom talent ranks apply exact per-tier values");
}
void level_and_live_attributes() {
  auto value = make_world({12, 47, 48, 22, 17, 32, 100, 86});
  const auto body = player(*value).body;
  check(near(value->profile(body)->max_health, 260), "spawn uses current level health and talent");
  check(near(value->profile(body)->damage, 25 * 1.38 * 1.38),
        "body collision stat uses WASM baseline and sharp edges");
  const auto stats = value->player_stats(player(*value).life);
  check(near(stats.heal_multiplier, 1.15) && near(stats.reload_multiplier, .9) &&
            near(stats.vision_delta, .25),
        "healing reload and vision reach world stats");
  value->enqueue_level(core::AccountId(1), 55);
  value->step(.05);
  check(value->profile(body)->max_health > 15000 && value->profile(body)->damage > 2700,
        "level changes update live stats at tick boundary");
  value->enqueue_talents(core::AccountId(1), {});
  value->step(.05);
  check(near(value->profile(body)->max_health, w::level_base_stats(55).health),
        "reset removes health effects");
}
void slots_copies_and_health() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::sand, w::Rarity::common};
  loadout[5] = {w::Petal::basic, w::Rarity::common};
  auto value = make_world({}, loadout);
  check(value->petal_states().size() == 4,
        "locked sixth slot stays inactive while sand has four physical copies");
  auto original = value->petal_states()[0].entity;
  const double base_health = value->profile(original)->max_health;
  value->profile(original)->health = base_health / 2;
  value->enqueue_talents(core::AccountId(1), {7, 85, 100});
  value->step(.05);
  check(value->petal_states().size() == 6,
        "loadout unlock and legendary duplicator add real entities");
  check(!value->profile(original) &&
            std::ranges::all_of(value->petal_states(),
                [](const auto& slot) { return !slot.entity.valid() && slot.reload_remaining > 0; }),
        "talent activation restarts all nonpassive petal cooldowns");
  steps(*value, 100);
  const auto restored = value->petal_states()[0].entity;
  check(value->profile(restored) && near(value->profile(restored)->health,
                                         value->profile(restored)->max_health),
        "the recharged petal returns at full health");
  check(near(value->profile(restored)->max_health, base_health * 1.1499999761581421),
        "petal health affects spawned authoritative health");
  value->enqueue_talents(core::AccountId(1), {});
  value->step(.05);
  check(value->petal_states().size() == 4 && !value->profile(restored),
        "reset removes extra copies and restarts the remaining petal cooldowns");
}
void toxicity_poison_and_second_chance() {
  auto value = make_world({74, 75, 83, 68});
  const auto body = player(*value).body;
  const auto position = value->bodies().find(body)->position;
  const auto mob = value->spawn_mob(w::Mob::rock, position + core::Vec2{35, 0}, 35, 10000);
  value->profile(mob)->damage = 0;
  value->step(.05);
  check(near(value->profile(mob)->status.poison_dps, 25 * .6 * 1.0625 * 1.2),
        "body toxicity and poison damage apply to actual contact");
  check(near(value->profile(mob)->status.poison_until - value->elapsed(), 1 / 1.2),
        "concentration shortens the actual poison status");
  value->profile(body)->health = 10;
  value->profile(mob)->damage = 1000;
  value->bodies().find(body)->position = position;
  value->bodies().find(mob)->position = position + core::Vec2{35, 0};
  value->profile(body)->knockback = {};
  value->profile(mob)->knockback = {};
  value->step(.05);
  check(player(*value).phase == sim::PlayerPhase::alive && near(value->profile(body)->health, 1),
        "second chance prevents fatal contact and leaves one health");
  check(value->view(body)->invulnerable,
        "second chance exposes existing-client invulnerability state");
  value->bodies().find(body)->position = position;
  value->bodies().find(mob)->position = position + core::Vec2{35, 0};
  value->profile(body)->knockback = {};
  value->profile(mob)->knockback = {};
  value->step(.05);
  check(near(value->profile(body)->health, 1),
        "second chance immunity blocks repeated hits during duration");
  value->bodies().find(mob)->position = position + core::Vec2{1000, 0};
  steps(*value, 8);
  value->bodies().find(body)->position = position;
  value->bodies().find(mob)->position = position + core::Vec2{35, 0};
  value->profile(body)->knockback = {};
  value->profile(mob)->knockback = {};
  value->step(.05);
  check(player(*value).phase == sim::PlayerPhase::dead,
        "second chance cannot reactivate during cooldown");
}
void healing_summons_reload_and_pickup() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::rose, w::Rarity::common};
  auto value = make_world({22, 32}, loadout);
  const auto body = player(*value).body;
  value->profile(body)->health = 100;
  for (unsigned index = 0; index < 60; ++index) {
    value->step(.05);
    if (value->profile(body)->health > 100) {
      break;
    }
  }
  bool healed = false;
  for (const auto& event : value->events()) {
    const auto* health = event.get<w::event::HealthChange>();
    if (health && health->hit.cause == w::DamageCause::petal_heal) {
      healed = true;
      check(near(health->delta, 7.5 * 1.15), "medic modifies authoritative rose healing");
    }
  }
  check(healed, "rose actually healed through the damage pipeline");
  const auto slots = value->petal_states();
  check(
      !slots.empty() &&
          near(
              slots[0].reload_remaining,
              catalog()->petal(w::Petal::rose).rarities[w::Rarity::common]->reload_seconds.value() *
                  .9),
      "reload talent shortens real recharge");
  value->enqueue_talents(core::AccountId(1), {});
  value->step(.05);
  check(near(value->petal_states()[0].reload_remaining,
             *catalog()->petal(w::Petal::rose).rarities[w::Rarity::common]->reload_seconds - .05),
        "talent reset restarts the entire cooldown using the new reload multiplier");
  auto collector = make_world({73});
  bool picked = false;
  collector->set_pickup_handler([&](auto, const auto&) {
    picked = true;
    return true;
  });
  const auto center = collector->bodies().find(player(*collector).body)->position;
  collector->spawn_drop(w::Petal::basic, w::Rarity::common, center + core::Vec2{900, 0});
  steps(*collector, 7);
  check(picked && collector->drops().empty(), "magnetism extends authoritative pickup range");
  w::Loadout egg_loadout{};
  egg_loadout[0] = {w::Petal::beetle_egg, w::Rarity::common};
  auto summoner = make_world({27}, egg_loadout);
  const auto life = player(*summoner).life;
  const auto egg = summoner->petal_states()[0].entity;
  summoner->profile(egg)->health = 0;
  summoner->enqueue_input(core::ConnectionId(1), life,
                          {1, sim::input_baseline_bit | sim::input_attack_bit, 0, 0, 255, 1});
  steps(*summoner, 2);
  bool summoned = false;
  core::EntityId minion;
  for (const auto& entity : summoner->visible_entities()) {
    if (entity.kind == w::EntityKind::mob && entity.owner == core::AccountId(1)) {
      const auto& row = catalog()->petal(w::Petal::beetle_egg).rarities[w::Rarity::common];
      const double egg_health = row->attributes.at("mob_health");
      check(near(entity.max_health, egg_health * 1.15), "summoner scales the egg's exported minion health");
      check(near(summoner->profile(entity.id)->damage, row->attributes.at("mob_damage")),
            "summoner preserves the egg's exported minion damage");
      summoned = true;
      minion = entity.id;
    }
  }
  check(summoned, "egg produces an owned minion");
  summoner->profile(minion)->health = summoner->profile(minion)->max_health / 2;
  summoner->enqueue_talents(core::AccountId(1), {});
  summoner->step(.05);
  check(!summoner->profile(minion) && !summoner->petal_states()[0].entity.valid() &&
            summoner->petal_states()[0].reload_remaining > 0,
        "talent reset immediately removes Egg summons and starts a complete shell recharge");
}
void duplicated_passives_and_rotation() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::yin_yang, w::Rarity::rare};
  auto value = make_world({85, 90, 91}, loadout);
  check(value->petal_states().size() == 2, "super duplicator adds a real first-slot copy");
  check(near(value->petal_states()[0].phase, -.05 * 2.5),
        "duplicated Yin Yang does not apply its passive twice");
  loadout[0] = {w::Petal::faster, w::Rarity::common};
  auto faster = make_world({52}, loadout);
  check(near(faster->petal_states()[0].phase, .05 * (2.5 + .6 + .5)),
        "Faster and Petal Rotation add their radians per second");
}
void custom_talents_gameplay() {
  // 1. Swiftness & Immovable movement speed multipliers
  {
    auto swift = make_world({1, 2, 3, 4});
    check(near(swift->player_stats(player(*swift).life).speed_multiplier, 1.20),
          "swiftness4 scales movement speed by +20%");
    auto imm = make_world({5, 6, 20});
    check(near(imm->player_stats(player(*imm).life).speed_multiplier, 0.85),
          "immovable3 applies -15% movement speed trade-off");
    auto both = make_world({1, 2, 3, 4, 5, 6, 20});
    check(near(both->player_stats(player(*both).life).speed_multiplier, 1.20 * 0.85),
          "swiftness and immovable speed multipliers compose cleanly in world stats");
  }
  // 2. Immovable resists mob push & knockback without altering player-vs-player pushing
  {
    auto normal = make_world({});
    const auto nb = player(*normal).body;
    const auto n0 = normal->bodies().find(nb)->position;
    const auto nmob = normal->spawn_mob(w::Mob::ladybug, n0 + core::Vec2{10, 0}, 35, 5000);
    normal->profile(nmob)->damage = 0;
    normal->step(.05);
    const double normal_push = std::abs(normal->bodies().find(nb)->position.x - n0.x);

    auto heavy = make_world({5, 6, 20});
    const auto hb = player(*heavy).body;
    const auto h0 = heavy->bodies().find(hb)->position;
    const auto hmob = heavy->spawn_mob(w::Mob::ladybug, h0 + core::Vec2{10, 0}, 35, 5000);
    heavy->profile(hmob)->damage = 0;
    heavy->step(.05);
    const double heavy_push = std::abs(heavy->bodies().find(hb)->position.x - h0.x);
    check(normal_push > 1.0 && heavy_push < normal_push * 0.25,
          "immovable3 dramatically reduces player displacement when colliding with a mob");

    // Resting contact with a mob applies base knockback reduced by 85% with immovable3 (60 -> 9)
    auto normal_kb_world = make_world({});
    const auto nkb = player(*normal_kb_world).body;
    const auto nk0 = normal_kb_world->bodies().find(nkb)->position;
    const auto nkmob = normal_kb_world->spawn_mob(w::Mob::rock, nk0 + core::Vec2{35, 0}, 35, 5000);
    normal_kb_world->profile(nkmob)->damage = 0;
    normal_kb_world->step(.05);
    const double normal_kb = std::hypot(normal_kb_world->profile(nkb)->knockback.x,
                                        normal_kb_world->profile(nkb)->knockback.y);

    auto heavy_kb_world = make_world({5, 6, 20});
    const auto hkb = player(*heavy_kb_world).body;
    const auto hk0 = heavy_kb_world->bodies().find(hkb)->position;
    const auto hkmob = heavy_kb_world->spawn_mob(w::Mob::rock, hk0 + core::Vec2{35, 0}, 35, 5000);
    heavy_kb_world->profile(hkmob)->damage = 0;
    heavy_kb_world->step(.05);
    const double heavy_kb = std::hypot(heavy_kb_world->profile(hkb)->knockback.x,
                                       heavy_kb_world->profile(hkb)->knockback.y);
    check(normal_kb > 50.0 && near(heavy_kb, normal_kb * 0.15),
          "immovable3 reduces mob collision base knockback by exact 85%");

    // Sandstorm whirlpool pull is also reduced by 85% with immovable3
    auto storm_normal = make_world({});
    const auto snb = player(*storm_normal).body;
    const auto sn0 = storm_normal->bodies().find(snb)->position;
    const auto snm = storm_normal->spawn_mob(w::Mob::sandstorm, sn0 + core::Vec2{180, 0}, 40, 5000);
    storm_normal->profile(snm)->rarity = w::Rarity::super;
    storm_normal->profile(snm)->damage = 0;
    storm_normal->step(.05);
    const double storm_normal_kb = std::hypot(storm_normal->profile(snb)->knockback.x,
                                              storm_normal->profile(snb)->knockback.y);

    auto storm_heavy = make_world({5, 6, 20});
    const auto shb = player(*storm_heavy).body;
    const auto sh0 = storm_heavy->bodies().find(shb)->position;
    const auto shm = storm_heavy->spawn_mob(w::Mob::sandstorm, sh0 + core::Vec2{180, 0}, 40, 5000);
    storm_heavy->profile(shm)->rarity = w::Rarity::super;
    storm_heavy->profile(shm)->damage = 0;
    storm_heavy->step(.05);
    const double storm_heavy_kb = std::hypot(storm_heavy->profile(shb)->knockback.x,
                                             storm_heavy->profile(shb)->knockback.y);
    check(storm_normal_kb > 1.0 && near(storm_heavy_kb, storm_normal_kb * 0.15),
          "immovable3 reduces sandstorm whirlpool pull by exact 85%");

    // Player-vs-player push must remain symmetric even if one player has Immovable 3
    auto pvp = make_world({5, 6, 20});
    pvp->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    pvp->step(.05);
    const auto b1 = pvp->players().find_account(core::AccountId(1))->body;
    const auto b2 = pvp->players().find_account(core::AccountId(2))->body;
    const auto base = pvp->bodies().find(b1)->position;
    pvp->bodies().find(b1)->position = base;
    pvp->bodies().find(b2)->position = base + core::Vec2{10, 0};
    pvp->profile(b1)->knockback = {};
    pvp->profile(b2)->knockback = {};
    pvp->step(.05);
    const double d1 = std::abs(pvp->bodies().find(b1)->position.x - base.x);
    const double d2 = std::abs(pvp->bodies().find(b2)->position.x - (base.x + 10));
    check(d1 > 1.0 && std::abs(d1 - d2) < 1e-3,
          "immovable does not give an unfair pushing advantage against other players");
  }
  // 3. Wisdom scales mob defeat XP (+100% at tier 4)
  {
    auto kill_xp = [](w::TalentSet talents) {
      w::Loadout loadout{};
      loadout[0] = {w::Petal::stinger, w::Rarity::mythic};
      auto world = make_world(std::move(talents), loadout);
      std::uint64_t total_xp = 0;
      world->set_mob_defeat_handler([&](const w::MobDefeat& defeat) {
        total_xp += defeat.experience;
        return true;
      });
      const auto body = player(*world).body;
      const auto pos = world->bodies().find(body)->position;
      const auto mob = world->spawn_mob(w::Mob::rock, pos + core::Vec2{30, 0}, 30, 10);
      world->profile(mob)->damage = 0;
      world->step(.05);
      return total_xp;
    };
    const auto base_xp = kill_xp({});
    const auto wise_xp = kill_xp({11, 21, 41, 42, 43});
    check(base_xp > 0 && wise_xp == base_xp * 2,
          "wisdom4 doubles authoritative mob-defeat XP");
  }
  // 4. Vampirism Lv1 (lifesteal + per-sec cap + Target Dummy support + NPC exclusion) & Lv2 (kill siphon + shield)
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::stinger, w::Rarity::ultra};
    auto v1 = make_world({40, 46}, loadout);
    const auto b1 = player(*v1).body;
    const auto max_hp1 = v1->profile(b1)->max_health;
    v1->profile(b1)->health = max_hp1 * 0.5;
    // Target Dummy (MapObjectKind::target_dummy) triggers Vampirism lifesteal like Fang
    const auto p1 = v1->bodies().find(b1)->position;
    const auto dummy = v1->spawn_mob(w::Mob::rock, p1 + core::Vec2{25, 0}, 30, 1e9);
    v1->profile(dummy)->map_object = w::MapObjectKind::target_dummy;
    v1->profile(dummy)->damage = 0;
    v1->step(.05);
    const double dummy_gain = v1->profile(b1)->health - max_hp1 * 0.5;
    check(dummy_gain > 0.0 && dummy_gain <= max_hp1 * 0.10 + 1e-6,
          "vampirism heals from hitting Target Dummy within 10% max HP/s cap");

    // Non-combat NPCs (e.g. Trader) must NOT trigger Vampirism
    auto v1_npc = make_world({40, 46}, loadout);
    const auto bn1 = player(*v1_npc).body;
    const auto max_hpn1 = v1_npc->profile(bn1)->max_health;
    v1_npc->profile(bn1)->health = max_hpn1 * 0.5;
    const auto pn1 = v1_npc->bodies().find(bn1)->position;
    const auto trader = v1_npc->spawn_mob(w::Mob::rock, pn1 + core::Vec2{25, 0}, 30, 1e9);
    v1_npc->profile(trader)->map_object = w::MapObjectKind::trader;
    v1_npc->profile(trader)->damage = 0;
    v1_npc->step(.05);
    check(near(v1_npc->profile(bn1)->health, max_hpn1 * 0.5),
          "vampirism does not heal from non-combat NPCs");

    // Hitting a real high-HP mob heals via 0.3% lifesteal, capped at 10% max HP/s
    auto v1_mob = make_world({40, 46}, loadout);
    const auto bm1 = player(*v1_mob).body;
    const auto max_hpm1 = v1_mob->profile(bm1)->max_health;
    v1_mob->profile(bm1)->health = max_hpm1 * 0.4;
    const auto pm1 = v1_mob->bodies().find(bm1)->position;
    const auto target1 = v1_mob->spawn_mob(w::Mob::rock, pm1 + core::Vec2{25, 0}, 30, 10000000);
    v1_mob->profile(target1)->damage = 0;
    v1_mob->step(.05);
    const double gained1 = v1_mob->profile(bm1)->health - max_hpm1 * 0.4;
    check(gained1 > 0.0 && gained1 <= max_hpm1 * 0.10 + 1e-6 &&
              near(v1_mob->profile(bm1)->status.shield, 0.0),
          "vampirism1 heals from enemy mob damage within 10% max HP/s cap and adds no shield");

    // Vampirism Lv2: kill siphon (+5% max HP) + overheal shield (capped at 20% max HP)
    auto v2 = make_world({40, 46, 89}, loadout);
    const auto b2 = player(*v2).body;
    const auto max_hp2 = v2->profile(b2)->max_health;
    v2->profile(b2)->health = max_hp2;
    const auto p2 = v2->bodies().find(b2)->position;
    const auto mob2 = v2->spawn_mob(w::Mob::rock, p2 + core::Vec2{25, 0}, 30, 5);
    v2->profile(mob2)->damage = 0;
    v2->step(.05);
    check(near(v2->profile(b2)->health, max_hp2) &&
              v2->profile(b2)->status.shield >= max_hp2 * 0.045 &&
              v2->profile(b2)->status.shield <= max_hp2 * 0.20 + 1e-6,
          "vampirism2 converts overheal from kill siphon into native flower shield up to 20% max HP");

    // Existing larger Shell shield must never be shrunk by Vampirism Lv2 overheal
    v2->profile(b2)->status.shield = max_hp2 * 0.40;
    const auto mob3 = v2->spawn_mob(w::Mob::rock, p2 + core::Vec2{25, 0}, 30, 5);
    v2->profile(mob3)->damage = 0;
    v2->step(.05);
    check(v2->profile(b2)->status.shield > max_hp2 * 0.38,
          "vampirism2 overheal shield never shrinks a larger existing shield");
  }
}
}
int main() {
  florr::world::WorldInstance::enable_event_diagnostics();
  try {
    definitions_and_effects();
    level_and_live_attributes();
    slots_copies_and_health();
    toxicity_poison_and_second_chance();
    healing_summons_reload_and_pickup();
    duplicated_passives_and_rotation();
    custom_talents_gameplay();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  std::cout << "Talent gameplay contracts passed\n";
}

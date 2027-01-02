#include "world/world_instance.hpp"
#include "world/interactions.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace core = florr::core;
namespace sim = florr::sim;
namespace w = florr::world;

namespace {
void check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

std::shared_ptr<const w::WorldCatalog> catalog() {
  static const auto value = std::make_shared<const w::WorldCatalog>(w::WorldCatalog::load(
      std::string(WORLD_SOURCE_ROOT) + "/data/catalog/catalog.json"));
  return value;
}

std::unique_ptr<w::WorldInstance> world(w::Loadout equipment = {}, w::TalentSet talents = {},
                                       double initial_mana = 0, const std::string& map_id = "fixture") {
  auto map = w::GardenMap::load_from_text(R"({
    "schema":"world.compiled-map/1","mapId":")" + map_id + R"(","source":{"sha256":"test"},
    "grid":{"width":100,"height":100,"tileWidth":64},
    "bounds":{"minX":0,"minY":0,"maxX":6400,"maxY":6400},
    "playableRegion":{"minX":0,"minY":0,"maxX":6400,"maxY":6400},
    "spawn":[3000,3000],"collision":[],"spawnAreas":[],"checkpoints":[],"warps":[],
    "respawnAreas":[],
    "shortcuts":[{"bounds":{"minX":400,"minY":100,"maxX":500,"maxY":500},
                   "shape":{"kind":"rectangle","points":[[400,100],[500,100],[500,500],[400,500]]}}]
  })");
  auto shared_map = std::make_shared<const w::GardenMap>(std::move(map));
  auto result = std::make_unique<w::WorldInstance>(core::WorldInstanceId(92), shared_map,
                                                   7, catalog());
  result->enqueue_loadout(core::AccountId(1), equipment);
  result->enqueue_talents(core::AccountId(1), talents);
  result->enqueue_join(core::AccountId(1), core::ConnectionId(1));
  result->enqueue_fixture("empty");
  result->step(.05);
  if (initial_mana > 0) {
    auto incoming = *result->transfer_snapshot(core::AccountId(1));
    incoming.mana = initial_mana;
    result = std::make_unique<w::WorldInstance>(core::WorldInstanceId(93), shared_map, 7, catalog());
    check(result->accept_transfer(incoming, {3000, 3000}), "mana-seeded fixture transfer");
    result->enqueue_fixture("empty");
    result->step(.05);
  }
  const auto* owner = result->players().find_account(core::AccountId(1));
  check(owner != nullptr, "fixture player joins the requested map");
  result->profile(owner->body)->status.invulnerable_until = 0;
  return result;
}

const sim::PlayerRecord& player(const w::WorldInstance& instance) {
  return *instance.players().find_account(core::AccountId(1));
}

void steps(w::WorldInstance& instance, unsigned count) {
  while (count--) instance.step(.05);
}

core::EntityId petal(w::WorldInstance& instance, w::Petal kind, core::Vec2 position,
                     w::Rarity rarity = w::Rarity::common) {
  return instance.spawn_petal_from_catalog(player(instance).life, kind, rarity, position, 65, 0);
}

void projectile_hit(w::WorldInstance& instance, core::EntityId target, double damage,
                    bool hostile = false, w::Petal kind = w::Petal::basic) {
  const auto point = instance.bodies().find(target)->position;
  const auto source = instance.spawn_entity(w::EntityKind::projectile, "test hit", point, 1, 100,
      hostile ? core::AccountId{} : player(instance).account,
      hostile ? core::LifeId{} : player(instance).life);
  auto* value = instance.profile(source);
  value->petal = kind;
  value->hostile = hostile;
  value->damage = damage;
  value->lifetime = instance.elapsed() + 1;
}

void bean_fixed_damage_and_allied_bonus() {
  auto instance = world();
  for (const auto& tier : w::rarity_registry) {
    const auto& rules = catalog()->petal(w::Petal::bean).rarities[tier.kind];
    const auto scale = std::pow(3., std::min(tier.client_id, 8u));
    check(rules && rules->damage == 20 * scale && rules->damage_alone == 30 * scale &&
              !rules->damage_range,
          "Bean loads two fixed damage values, including inherited Unique");
    const auto bean = petal(*instance, w::Petal::bean, {3065, 3000}, tier.kind);
    const auto* value = instance->profile(bean);
    const auto state = instance->petal_states().back();
    check(value && state.entity == bean && state.damage == value->damage &&
              value->damage == 20 * scale,
          "Bean starts at its fixed default damage in both the entity and orbit slot");
  }

  for (const std::string map : {"garden", "hel", "battle_royale", "br/fixture", "pvp1"}) {
    auto battle = world({}, {}, 0, map);
    battle->enqueue_loadout(core::AccountId(2), {});
    battle->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    battle->step(.05);
    const auto owner = player(*battle).body;
    const auto other = battle->players().find_account(core::AccountId(2))->body;
    const auto bean = petal(*battle, w::Petal::bean, {3065, 3000});
    const auto base = battle->profile(bean)->damage;
    const auto target = battle->spawn_mob(w::Mob::rock, {3065, 3000}, 15, 1e6);
    battle->profile(target)->armor = battle->profile(target)->damage = 0;
    const auto hit = [&](double distance, double damage) {
      battle->bodies().find(owner)->position = {3000, 3000};
      battle->bodies().find(other)->position = {3000 - distance, 3000};
      battle->bodies().find(target)->position = battle->bodies().find(bean)->position;
      battle->step(.001);
      unsigned hits{};
      for (const auto& event : battle->events()) {
        const auto* change = event.get<w::event::HealthChange>();
        if (event.tick != battle->tick() || event.entity != target || !change ||
            change->hit.source.entity != bean) continue;
        ++hits;
        check(std::abs(-change->delta - damage) < 1e-6,
              "Bean selects fixed damage based on all nearby allied flowers");
      }
      check(hits == 10 && battle->profile(bean)->damage == base,
            "Bean's ten durability exchanges leave its base unchanged");
    };
    const bool cooperative = map == "garden";
    hit(300, cooperative ? 20 : 30);  // A non-squad allied flower counts.
    hit(500, cooperative ? 20 : 30);  // Distance is measured from the wearer.
    hit(501, 30);
    hit(300, cooperative ? 20 : 30);
    battle->set_squad_handler([](core::AccountId) {
      return std::vector{core::AccountId(1), core::AccountId(2)};
    });
    hit(500, cooperative ? 20 : 30);
    if (!cooperative) continue;
    const auto summon = battle->spawn_mob(w::Mob::rock, {3000, 3200}, 15, 1e6);
    battle->profile(summon)->owner = core::AccountId(2);
    battle->profile(summon)->owner_life = battle->players().find_account(core::AccountId(2))->life;
    hit(501, 30);  // A teammate's summon alone is not an allied flower.
    hit(300, 20);
    battle->profile(other)->status.corrupted_until = battle->elapsed() + 5;
    hit(300, 30);
    battle->profile(other)->status.corrupted_until = 0;
    hit(300, 20);
    battle->profile(owner)->status.corrupted_until = battle->elapsed() + 5;
    hit(300, 30);
    battle->profile(owner)->status.corrupted_until = 0;
    hit(300, 20);
    battle->enqueue_leave(core::ConnectionId(2), sim::LeaveKind::disconnected);
    hit(300, 30);
  }
}

void tomato_damage_grows_after_activation() {
  for (const auto& tier : w::rarity_registry) {
    auto instance = world();
    const auto& rules = catalog()->petal(w::Petal::tomato).rarities[tier.kind];
    check(rules && rules->damage_range, "Tomato exports a damage range at every rarity");
    const double low = rules->damage_range->front();
    const double high = rules->damage_range->back();
    const double base_radius = catalog()->petal(w::Petal::tomato).simulation_radius;
    const auto tomato = petal(*instance, w::Petal::tomato, {3065, 3000}, tier.kind);
    auto* value = instance->profile(tomato);
    check(value && std::abs(value->damage - low) < 1e-6 &&
              std::abs(value->radius - base_radius) < 1e-6 &&
              std::abs(value->display_radius - base_radius) < 1e-6,
          "Tomato starts at its rarity's low damage and base radius");
    check(std::abs(high - low * 14) < std::max(1e-6, high * 1e-12),
          "Tomato's upper damage endpoint is fourteen times its lower endpoint");

    for (int i = 0; i < 20; ++i) instance->step(.05);
    check(std::abs(value->damage - low) < 1e-6 &&
              std::abs(value->radius - base_radius) < 1e-6,
          "Tomato waits through its one-second activation delay before growing");
    for (int i = 0; i < 10; ++i) instance->step(.05);
    const double middle = (low + high) / 2;
    check(std::abs(value->damage - middle) < 1e-5 &&
              std::abs(value->radius - base_radius * 1.75) < 1e-6 &&
              std::abs(value->display_radius - value->radius) < 1e-9,
          "Tomato damage and collision/display radius grow together halfway through");
    for (int i = 0; i < 10; ++i) instance->step(.05);
    check(std::abs(value->damage - high) < 1e-5 &&
              std::abs(value->radius - base_radius * 2.5) < 1e-6 &&
              std::abs(value->display_radius - value->radius) < 1e-9,
          "Tomato reaches and clamps at maximum damage and radius after one growth second");
    for (int i = 0; i < 20; ++i) instance->step(.05);
    check(std::abs(value->damage - high) < 1e-5 &&
              std::abs(value->radius - base_radius * 2.5) < 1e-6,
          "A fully grown Tomato keeps its maximum values");

    const auto target = instance->spawn_mob(w::Mob::rock,
        instance->bodies().find(tomato)->position + core::Vec2{34, 0}, 15, 1e6);
    instance->profile(target)->armor = 0;
    instance->profile(target)->damage = 0;
    instance->step(.001);
    check(std::any_of(instance->events().begin(), instance->events().end(), [&](const auto& event) {
            const auto* change = event.template get<w::event::HealthChange>();
            return event.entity == target && change && change->hit.source.entity == tomato &&
                   change->delta < 0;
          }),
          "A grown Tomato produces a real positive-damage contact against a mob");
  }
}

void attraction_eligibility() {
  for (const auto kind : {w::Petal::wing, w::Petal::lightning, w::Petal::heavy,
                          w::Petal::bean, w::Petal::triangle, w::Petal::domino,
                          w::Petal::privet, w::Petal::golden_leaf, w::Petal::lentil,
                          w::Petal::starfish, w::Petal::yucca}) {
    auto instance = world();
    auto rules = instance->combat_rules();
    rules.orbit_speed = .001;
    instance->set_combat_rules(rules);
    const auto source = petal(*instance, kind, {3065, 3000}, w::Rarity::ultra);
    const auto target = instance->spawn_mob(w::Mob::rock, {3140, 3000}, 50, 1e9);
    instance->profile(target)->damage = 0;
    instance->step(.001);
    const auto* value = instance->profile(source);
    check(value && value->attraction_target == target,
          "eligible orbiting petals acquire a nearby mob");
  }
  for (const auto kind : {w::Petal::magnet, w::Petal::shell, w::Petal::plank,
                          w::Petal::compass, w::Petal::laser, w::Petal::rubber, w::Petal::jelly}) {
    auto instance = world();
    auto rules = instance->combat_rules();
    rules.orbit_speed = .001;
    instance->set_combat_rules(rules);
    const auto source = petal(*instance, kind, {3065, 3000}, w::Rarity::ultra);
    const auto target = instance->spawn_mob(w::Mob::rock, {3140, 3000}, 50, 1e9);
    instance->profile(target)->damage = 0;
    instance->step(.001);
    const auto* value = instance->profile(source);
    check(value && !value->attraction_target.valid(),
          "defensive, utility, Laser and Jelly petals do not acquire petal attraction");
  }
}

void starfish_and_yucca_attract_to_dummy() {
  for (const auto kind : {w::Petal::starfish, w::Petal::yucca}) {
    auto instance = world();
    const auto center = instance->bodies().find(player(*instance).body)->position;
    const auto radius = instance->combat_rules().attack_radius;
    const auto rarity = kind == w::Petal::starfish ? w::Rarity::ultra : w::Rarity::super;
    const auto source = petal(*instance, kind, center + core::Vec2{radius, 0}, rarity);
    // Jungle: the dummy is just beyond the attack orbit and off the petal's radial axis.
    const auto dummy_radius =
        w::map_object_radius_for_rarity(w::MapObjectKind::target_dummy, w::Rarity::super);
    const auto dummy = instance->spawn_entity(w::EntityKind::mob, "Target Dummy",
        center + core::Vec2{radius + dummy_radius + 30, -50}, dummy_radius, 1e10);
    instance->profile(dummy)->map_object = w::MapObjectKind::target_dummy;
    instance->profile(dummy)->rarity = w::Rarity::super;
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0, 0, 255, 1});
    instance->step(.015);
    const auto* body = instance->bodies().find(source);
    const auto* value = instance->profile(source);
    check(body && value && value->attraction_target == dummy,
          "Starfish and Yucca acquire a training dummy without Lentil");
    const auto radial = body->position - center;
    check(radial.length() > radius, "attraction pulls the petal beyond its attack orbit");
    if (kind == w::Petal::starfish) {
      const auto phase = value->orbit_phase;
      check((body->facing - core::Vec2{std::cos(phase), std::sin(phase)}).length() < 1e-6,
            "Starfish follows its orbit phase during attraction without Lentil");
    }
    bool hit = false;
    for (int i = 0; i < 10 && !hit; ++i) {
      instance->step(.015);
      for (const auto& event : instance->events()) {
        const auto* change = event.get<w::event::HealthChange>();
        if (event.entity == dummy && change && change->hit.source.entity == source &&
            change->delta < 0) hit = true;
      }
    }
    check(hit, "the attracted petal reaches and damages the dummy");
  }
}

void starfish_facing_with_lentil() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::starfish, w::Rarity::ultra};
  loadout[1] = {w::Petal::lentil, w::Rarity::ultra};
  auto instance = world(loadout);
  instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                          {1, sim::input_defend_bit, 0, 0, 255, 1});
  steps(*instance, 10);
  core::EntityId starfish, lentil;
  for (const auto& slot : instance->petal_states()) {
    if (slot.kind == w::Petal::starfish) starfish = slot.entity;
    if (slot.kind == w::Petal::lentil) lentil = slot.entity;
  }
  check(starfish.valid() && lentil.valid(), "Starfish and Lentil materialize");
  // Jungle: only Starfish is pulled off the defense orbit. Lentil gives an
  // independent reference for the direction the narrow end should face.
  const auto center = instance->bodies().find(player(*instance).body)->position;
  const auto angle = instance->profile(starfish)->orbit_phase + std::numbers::pi / 3;
  const auto radius =
      w::map_object_radius_for_rarity(w::MapObjectKind::target_dummy, w::Rarity::super);
  // The edge is outside natural reach but within one Ultra Lentil's bonus.
  const auto dummy = instance->spawn_entity(w::EntityKind::mob, "Target Dummy",
      center + core::Vec2{std::cos(angle), std::sin(angle)} * (radius + 94), radius, 1e10);
  instance->profile(dummy)->map_object = w::MapObjectKind::target_dummy;
  instance->profile(dummy)->rarity = w::Rarity::super;
  bool pulled_off_axis = false;
  for (int i = 0; i < 4; ++i) {
    instance->step(.015);
    const auto* body = instance->bodies().find(starfish);
    const auto* opposite = instance->profile(lentil);
    check(body && opposite && instance->profile(starfish)->attraction_target == dummy &&
              !opposite->attraction_target.valid(), "only Starfish is drawn to the dummy");
    const auto phase = opposite->orbit_phase;
    const core::Vec2 expected{-std::cos(phase), -std::sin(phase)};
    const auto radial = core::normalized_or(body->position - center, expected, 1e-9);
    pulled_off_axis |= radial.dot(expected) < .98;
    check((body->facing - expected).length() < 1e-6,
          "the displaced Starfish keeps turning opposite Lentil's orbit phase");
  }
  check(pulled_off_axis, "the pull separates Starfish's actual bearing from its orbit phase");
}

void non_extending_attack_petals_stay_neutral() {
  w::Loadout magic_support{};
  magic_support[0] = {w::Petal::orb, w::Rarity::ultra};
  for (const auto kind : {w::Petal::ankh, w::Petal::magic_cotton,
                          w::Petal::magic_bubble, w::Petal::amulet, w::Petal::basil,
                          w::Petal::lotus, w::Petal::rubber, w::Petal::compass,
                          w::Petal::stick,
                          w::Petal::magic_stick, w::Petal::web, w::Petal::electric_web,
                          w::Petal::honey, w::Petal::monstera, w::Petal::uranium}) {
    auto instance = world(magic_support, {}, 1e6);
    const auto entity = petal(*instance, kind, {3065, 3000}, w::Rarity::ultra);
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0, 0, 255, 1});
    instance->step(.001);
    const auto* attacked = instance->profile(entity);
    if (!attacked || std::abs(attacked->orbit_radius - instance->combat_rules().neutral_radius) >= 1e-6) {
      throw std::runtime_error(std::string("attack radius mismatch for ") + std::string(w::petal_sid(kind)) +
                               " entity=" + std::to_string(entity.valid()) +
                               " radius=" + std::to_string(attacked ? attacked->orbit_radius : -1.0));
    }
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {2, sim::input_defend_bit, 0, 0, 255, 1});
    instance->step(.001);
    const auto* defended = instance->profile(entity);
    if (!defended || std::abs(defended->orbit_radius - instance->combat_rules().defend_radius) >= 1e-6) {
      throw std::runtime_error(std::string("defend radius mismatch for ") + std::string(w::petal_sid(kind)) +
                               " radius=" + std::to_string(defended ? defended->orbit_radius : -1.0));
    }
  }
  {
    auto instance = world();
    const auto shovel = petal(*instance, w::Petal::shovel, {3065, 3000}, w::Rarity::ultra);
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0, 0, 255, 1});
    instance->step(.001);
    const auto* attacked = instance->profile(shovel);
    check(attacked && std::abs(attacked->orbit_radius - instance->combat_rules().neutral_radius) < 1e-6,
          "Shovel stays at neutral radius while attacking");
  }
}

void extending_support_petals_follow_stance() {
  for (const auto kind : {w::Petal::yggdrasil, w::Petal::mark,
                          w::Petal::yucca, w::Petal::starfish,
                          w::Petal::beetle_egg, w::Petal::ant_egg}) {
    auto instance = world();
    const auto entity = petal(*instance, kind, {3065, 3000}, w::Rarity::ultra);
    std::uint32_t sequence = 1;
    const auto verify_radius = [&](std::uint8_t buttons, double radius) {
      instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                              {sequence++, buttons, 0, 0, 255, 1});
      instance->step(.001);
      const auto* value = instance->profile(entity);
      if (!value || std::abs(value->orbit_radius - radius) >= 1e-6) {
        throw std::runtime_error(std::string("stance radius mismatch for ") +
                                 std::string(w::petal_sid(kind)));
      }
    };
    verify_radius(0, instance->combat_rules().neutral_radius);
    verify_radius(sim::input_attack_bit, instance->combat_rules().attack_radius);
    verify_radius(sim::input_defend_bit, instance->combat_rules().defend_radius);
    verify_radius(0, instance->combat_rules().neutral_radius);
  }
}

void dandelion_copies_follow_the_orbit() {
  w::Loadout equipment{};
  equipment[0] = {w::Petal::dandelion, w::Rarity::ultra};
  equipment[1] = {w::Petal::basic, w::Rarity::common};
  auto instance = world(equipment);
  steps(*instance, 60);
  std::vector<core::Vec2> positions;
  for (const auto& state : instance->petal_states()) {
    if (state.kind == w::Petal::dandelion) {
      const auto* body = instance->bodies().find(state.entity);
      check(body != nullptr, "every recharged Dandelion copy has a body");
      positions.push_back(body->position);
    }
  }
  check(positions.size() == 3, "Ultra Dandelion has three copies");
  for (std::size_t i = 0; i < positions.size(); ++i) {
    for (std::size_t j = i + 1; j < positions.size(); ++j) {
      check((positions[i] - positions[j]).length() > 70,
            "Dandelion copies occupy successive orbit positions instead of a tight cluster");
    }
  }
}

void poo_changes_acquisition_only() {
  auto instance = world();
  const auto soldier = instance->spawn_mob_from_catalog(w::Mob::ant_soldier, w::Rarity::common,
                                                        {3320, 3000});
  instance->profile(soldier)->damage = 0;
  instance->step(.05);
  check(instance->view(soldier)->mob_state & 1, "Soldier acquires a flower before Poo is equipped");
  petal(*instance, w::Petal::poo, {2935, 3000}, w::Rarity::ultra);
  for (unsigned tick = 0; tick < 160; ++tick) {
    instance->bodies().find(soldier)->position = {3320, 3000};
    instance->profile(soldier)->knockback = {};
    instance->step(.05);
  }
  check(instance->player_stats(player(*instance).life).aggro_multiplier < .2,
        "Ultra Poo reduces the acquisition range");
  check(instance->view(soldier)->mob_state & 1,
        "equipping Poo preserves an existing lock beyond the sight-memory window");
  const auto second = instance->spawn_mob_from_catalog(w::Mob::ant_soldier, w::Rarity::common,
                                                       {3000, 3280});
  instance->step(.05);
  check(!(instance->view(second)->mob_state & 1), "Poo still prevents new distant acquisition");
}

void moon_orbit_and_bubble_recipient() {
  for (const auto bubble_kind : {w::Petal::bubble, w::Petal::magic_bubble}) {
    w::Loadout equipment{};
    equipment[0] = {w::Petal::magic_cactus, w::Rarity::common};
    auto instance = world(equipment, {}, 100);
    auto rules = instance->combat_rules();
    rules.orbit_speed = .001;
    instance->set_combat_rules(rules);
    const auto flower = player(*instance).body;
    const double mythic_moon_radius = 6 * 28.5714286;
    const auto moon = petal(*instance, w::Petal::moon, {3400, 3000}, w::Rarity::mythic);
    const auto basic = petal(*instance, w::Petal::basic, {3400 + mythic_moon_radius + 40, 3000});
    const auto bubble = petal(*instance, bubble_kind, {3400 + mythic_moon_radius + 40, 3000});
    check(bubble.valid(), "the Bubble materializes before activation");
    steps(*instance, 40);
    check(std::abs(instance->profile(moon)->radius - mythic_moon_radius) < 1e-4,
          "Moon uses the native client.wasm rarity-dependent radius");
    const auto moon_before = instance->bodies().find(moon)->position;
    const auto flower_before = instance->bodies().find(flower)->position;
    const auto offset = instance->bodies().find(basic)->position - moon_before;
    check(std::abs(offset.length() - (mythic_moon_radius + 40)) < 3 &&
              (moon_before - core::Vec2{3400, 3000}).length() < 1e-6,
          "ordinary petals clear Moon's native rendered surface while the anchor stays independent of the flower");
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
        {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, 0, 255, 1});
    // Magic Bubble follows the flower's aim when its controller is stationary.
    if (bubble_kind == w::Petal::magic_bubble) {
      instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
          {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, .01, 255, 1});
    }
    instance->step(.05);
    check(!instance->bodies().find(bubble), "defending pops the Bubble");
    check((instance->bodies().find(moon)->position - moon_before).length() > 1,
          "Bubble pushes the Moon orbit anchor");
    check(instance->profile(flower)->knockback == core::Vec2{} &&
              (instance->bodies().find(flower)->position - flower_before).length() < .01,
          "Bubble does not apply recoil to the flower while Moon is active");
  }
}

void moon_anchor_petal_reload_and_radial_direction() {
  // 1. Player stands to the right of Moon while Bubble's orbit slot is on the left.
  //    Reloading Bubble while holding defend must materialize at Moon and keep pushing
  //    Moon right instead of spawning on the distant player and pushing Moon left.
  {
    auto instance = world();
    auto rules = instance->combat_rules();
    rules.orbit_speed = .001;
    instance->set_combat_rules(rules);
    const auto flower = player(*instance).body;
    instance->bodies().find(flower)->position = {3900, 3000};
    instance->profile(flower)->previous_position = {3900, 3000};
    const double eternal_moon_radius = 9 * 28.5714286;
    const auto moon = petal(*instance, w::Petal::moon, {3000, 3000}, w::Rarity::eternal);
    const auto leaf = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::basic, w::Rarity::eternal,
        {3000, 3000 + eternal_moon_radius + 40}, 65, std::numbers::pi / 2);
    const auto initial_bubble = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::bubble, w::Rarity::eternal,
        {3000 - eternal_moon_radius - 40, 3000}, 65, std::numbers::pi);
    check(initial_bubble.valid(), "initial Eternal Bubble materializes on the left of Moon");
    steps(*instance, 4);
    check(instance->profile(leaf)->orbit_radius > eternal_moon_radius + 39 &&
              (instance->bodies().find(leaf)->position - instance->bodies().find(moon)->position)
                      .length() > eternal_moon_radius + 35,
          "neutral orbit clears Eternal Moon's native 257.14 rendered radius");
    double previous_x = instance->bodies().find(moon)->position.x;
    int pops = 0;
    bool reloaded_away_from_moon = false;
    bool pushed_left = false;
    bool defend_cleared_moon = false;
    std::uint32_t seq = 1;
    for (int tick = 0; tick < 16; ++tick) {
      instance->enqueue_input(
          core::ConnectionId(1), player(*instance).life,
          {seq++, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, 0,
           255, 1});
      const auto cursor = instance->events().size();
      instance->step(.05);
      if (instance->profile(leaf)->orbit_radius > eternal_moon_radius + 14) {
        defend_cleared_moon = true;
      }
      const double moon_x = instance->bodies().find(moon)->position.x;
      if (moon_x + 1e-6 < previous_x) {
        pushed_left = true;
      }
      previous_x = moon_x;
      for (std::size_t i = cursor; i < instance->events().size(); ++i) {
        const auto& ev = instance->events()[i];
        if (std::holds_alternative<w::event::PetalPropel>(ev.payload)) {
          ++pops;
        }
        if (std::holds_alternative<w::event::PetalRecharged>(ev.payload)) {
          if (std::abs(ev.position.x - moon_x) > 150) {
            reloaded_away_from_moon = true;
          }
        }
      }
    }
    check(defend_cleared_moon,
          "defending orbit stays outside Eternal Moon's native 257.14 rendered radius");
    check(pops >= 3, "holding defend triggers multiple Eternal Bubble reload-and-propel cycles");
    check(!reloaded_away_from_moon,
          "reloaded Bubble materializes at the active Moon anchor rather than the distant flower");
    check(!pushed_left && instance->bodies().find(moon)->position.x > 3150,
          "Bubble on the left of Moon continuously propels Moon right even when the player stands right of Moon");
  }

  // 2. Web, Missile, Laser, and Pearl orbiting on the right of Moon (between Moon and a
  //    distant player further right) must orient, launch, and leash radially away from Moon.
  {
    auto instance = world();
    auto rules = instance->combat_rules();
    rules.orbit_speed = .001;
    instance->set_combat_rules(rules);
    const auto flower = player(*instance).body;
    instance->bodies().find(flower)->position = {4200, 3000};
    instance->profile(flower)->previous_position = {4200, 3000};
    const auto moon = petal(*instance, w::Petal::moon, {3000, 3000}, w::Rarity::mythic);
    const auto web = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::web, w::Rarity::common, {3212, 3000}, 65, 0);
    const auto missile = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::missile, w::Rarity::common, {3212, 3000}, 65, 0);
    const auto laser = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::laser, w::Rarity::common, {3212, 3000}, 65, 0);
    const auto pearl = instance->spawn_petal_from_catalog(
        player(*instance).life, w::Petal::pearl, w::Rarity::common, {3160, 3000}, 65, 0);
    steps(*instance, 20);
    check(instance->bodies().find(laser)->facing.x > 0.9,
          "Laser on the right of Moon aims radially outward from Moon, not left away from the player");
    const double pearl_before = instance->bodies().find(pearl)->position.x;
    instance->enqueue_input(
        core::ConnectionId(1), player(*instance).life,
        {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit), 0, 0, 255,
         1});
    instance->step(.05);
    check(instance->profile(web)->web_flight && instance->profile(web)->velocity.x > 100,
          "Web on the right of Moon launches rightward away from Moon");
    check(instance->profile(missile)->kind == w::EntityKind::projectile &&
              instance->profile(missile)->velocity.x > 100,
          "Missile on the right of Moon launches rightward away from Moon");
    check(instance->bodies().find(pearl)->position.x > pearl_before,
          "Pearl deployed on the right of Moon is pushed rightward away from Moon");
    (void)moon;
  }
}

void moon_and_shortcut_collision_boxes() {
  auto instance = world();
  const auto moon = petal(*instance, w::Petal::moon, {3400, 3000}, w::Rarity::mythic);
  const auto rock = instance->spawn_mob(w::Mob::rock, {3500, 3000}, 60, 1e9);
  instance->profile(rock)->damage = 0;
  instance->step(.05);
  const double expected_separation = 6 * 28.5714286 + 60;
  check((instance->bodies().find(moon)->position - instance->bodies().find(rock)->position).length() >=
            expected_separation - 1e-4,
        "Moon's full native body separates from a solid mob");

  instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
  instance->step(.05);
  const auto first = player(*instance).body;
  const auto second = instance->players().find_account(core::AccountId(2))->body;
  instance->bodies().find(first)->position = {445, 300};
  instance->bodies().find(second)->position = {455, 300};
  instance->step(.05);
  check((instance->bodies().find(first)->position - instance->bodies().find(second)->position).length() >= 50 - 1e-5,
        "flowers retain their collision boxes inside a shortcut");
}

void second_chance_resets_after_continuing() {
  for (const bool return_to_menu : {false, true}) {
    auto instance = world({}, {68});
    const auto flower = player(*instance).body;
    const auto enemy = instance->spawn_mob(w::Mob::rock, {3035, 3000}, 35, 1e9);
    instance->profile(enemy)->damage = 1e6;
    instance->step(.05);
    check(player(*instance).phase == sim::PlayerPhase::alive && instance->profile(flower)->health == 1,
          "the first lethal hit consumes Second Chance");
    instance->profile(flower)->status.invulnerable_until = 0;
    instance->profile(flower)->status.second_chance_until = 0;
    instance->profile(flower)->knockback = {};
    instance->bodies().find(flower)->position = {3000, 3000};
    instance->bodies().find(enemy)->position = {3035, 3000};
    instance->step(.05);
    check(player(*instance).phase == sim::PlayerPhase::dead, "the cooldown prevents a second use in one run");
    instance->bodies().find(enemy)->position = {5000, 5000};
    if (return_to_menu) {
      instance->enqueue_leave(core::ConnectionId(1), sim::LeaveKind::voluntary);
      instance->step(.05);
      instance->enqueue_join(core::AccountId(1), core::ConnectionId(1));
    } else {
      instance->enqueue_respawn(core::ConnectionId(1), player(*instance).life);
    }
    instance->step(.05);
    const auto next = player(*instance).body;
    instance->profile(next)->status.invulnerable_until = 0;
    instance->profile(next)->health = 10;
    instance->bodies().find(enemy)->position = instance->bodies().find(next)->position + core::Vec2{35, 0};
    instance->step(.05);
    check(player(*instance).phase == sim::PlayerPhase::alive && instance->profile(next)->health == 1,
          "continuing after death resets Second Chance before its old cooldown expires");
  }
}

void privet_bursts_existing_poison_once() {
  for (const bool poisoned : {false, true}) {
    auto instance = world();
    const auto berry = petal(*instance, w::Petal::privet, {3160, 3000});
    const auto target = instance->spawn_mob(w::Mob::rock, {3160, 3000}, 40, 10000);
    instance->profile(target)->damage = 0;
    if (poisoned) {
      instance->profile(target)->status.poison_dps = 100;
      instance->profile(target)->status.poison_until = instance->elapsed() + 10;
    }
    instance->step(.001);
    double burst{};
    unsigned hits{};
    for (const auto& event : instance->events()) {
      const auto* health = event.get<w::event::HealthChange>();
      if (health && event.entity == target && health->hit.cause == w::DamageCause::privet) {
        burst -= health->delta;
        ++hits;
      }
    }
    check(poisoned ? hits == 1 && std::abs(burst - 20) < 1e-6 : hits == 0,
          "Privet bursts one fifth of existing poison DPS exactly once and has no base damage");
    check(!instance->profile(berry), "Privet breaks on contact even against a zero-damage mob");
  }
}

void chip_evades_damage_except_lightning() {
  auto instance = world();
  const auto chip = petal(*instance, w::Petal::chip, {3065, 3000});
  check(std::abs(instance->profile(chip)->evasion - .9) < 1e-6,
        "Chip receives its own catalog evasion");
  check(instance->profile(player(*instance).body)->evasion == 0,
        "Chip does not grant evasion to the flower");
  for (const auto kind : {w::DamageKind::physical, w::DamageKind::poison,
                          w::DamageKind::lightning}) {
    instance->profile(chip)->health = 1;
    const auto cursor = instance->event_cursor();
    for (unsigned hit = 0; hit < 200; ++hit) {
      if (kind == w::DamageKind::poison) {
        instance->profile(chip)->status.poison_dps = 1;
        instance->profile(chip)->status.poison_until = instance->elapsed() + .002;
      } else {
        projectile_hit(*instance, chip, .001, true,
                       kind == w::DamageKind::lightning ? w::Petal::blueberries : w::Petal::basic);
      }
      instance->step(.001);
    }
    instance->profile(chip)->status.poison_until = 0;
    unsigned dodges{};
    for (auto event = instance->events_after(cursor); event != instance->events().end(); ++event) {
      if (event->template is<florr::world::event::DamageDodged>() && event->entity == chip) ++dodges;
    }
    check(kind == w::DamageKind::lightning ? dodges == 0 : dodges > 150 && dodges < 200,
          "Chip evades about 90 percent of physical and poison hits, but never lightning");
  }
}

void card_keeps_type_and_uses_suit_stats() {
  auto instance = world();
  auto card = petal(*instance, w::Petal::card, {3065, 3000});
  check(instance->profile(card)->card_suit == 0 && instance->profile(card)->max_health == 30 &&
            instance->profile(card)->damage == 5,
        "a newly equipped Card starts as Spades");
  std::array<bool, 4> seen{};
  for (unsigned cycle = 0; cycle < 24; ++cycle) {
    const auto* value = instance->profile(card);
    check(value && value->petal == w::Petal::card && value->card_suit < 4,
          "Card remains a Card after recharging");
    const auto suit = value->card_suit;
    seen[suit] = true;
    check(value->max_health == std::array{30., 25., 20., 15.}[suit] &&
              value->damage == std::array{5., 10., 15., 20.}[suit],
          "Card health and damage match the visible suit");
    instance->profile(card)->health = 0;
    instance->step(.001);
    check(!instance->profile(card), "a lethal hit starts Card's recharge");
    steps(*instance, 52);
    card = {};
    for (const auto& state : instance->petal_states()) {
      if (state.kind == w::Petal::card) card = state.entity;
    }
  }
  check(std::all_of(seen.begin(), seen.end(), [](bool value) { return value; }),
        "Card can reroll all four suits after death");
}

void nazar_absorbs_physical_lightning_and_poison_per_tick() {
  auto instance = world();
  const auto nazar = petal(*instance, w::Petal::nazar, {3065, 3000});
  const auto flower = player(*instance).body;
  auto* value = instance->profile(flower);

  // Charge 1: lightning damage is reduced by 98%.
  const auto before_lightning = value->health;
  projectile_hit(*instance, flower, 10, true, w::Petal::blueberries);
  instance->step(.001);
  check(std::abs(before_lightning - value->health - .2) < 1e-6 &&
            instance->absorb_charges(player(*instance).life) == 2,
        "Nazar mitigates lightning damage by 98% and consumes one charge");

  // Charge 2: multiple poison sources and a mid-tick expiry boundary in the same tick
  // must be reduced by 98% while consuming only ONE Nazar charge for that tick.
  const double before_poison = value->health;
  value->status.poison_effects.push_back(
      w::PoisonEffect{.dps = 100.0, .until = instance->elapsed() + .025, .mob = w::Mob::spider});
  value->status.poison_effects.push_back(
      w::PoisonEffect{.dps = 100.0, .until = instance->elapsed() + .10, .mob = w::Mob::scorpion});
  instance->step(.05);
  // Raw poison in this tick: spider 100*0.025=2.5 + scorpion 100*0.05=5.0 -> 7.5 total; 2% = 0.15.
  check(std::abs(before_poison - value->health - .15) < 1e-6 &&
            instance->absorb_charges(player(*instance).life) == 1,
        "Nazar absorbs all poison sub-events in one tick using a single charge");

  // Charge 3: next tick's poison consumes the third charge and breaks Nazar.
  const double before_last_charge = value->health;
  instance->step(.05);
  // Raw poison in tick 2: scorpion 100*0.05=5.0 -> 2% = 0.10.
  check(std::abs(before_last_charge - value->health - .10) < 1e-6 &&
            !instance->profile(nazar) && instance->absorb_charges(player(*instance).life) == 0,
        "third charge absorbs the next poison tick and breaks Nazar into reload");

  // Unmitigated hit after Nazar breaks.
  const double before_full = value->health;
  projectile_hit(*instance, flower, 10, true);
  instance->step(.001);
  check(std::abs(before_full - value->health - 10) < 1e-6,
        "after Nazar breaks, subsequent damage is no longer mitigated");
}

void lightning_chain_measures_body_edges() {
  for (const double gap : {299., 301.}) {
    auto instance = world();
    petal(*instance, w::Petal::lightning, {3160, 3000});
    const auto first = instance->spawn_mob(w::Mob::rock, {3160, 3000}, 50, 1e9);
    const auto next = instance->spawn_mob(w::Mob::rock, {3160 + 50 + 100 + gap, 3000}, 100, 1e9);
    instance->profile(first)->damage = instance->profile(next)->damage = 0;
    instance->step(.001);
    const bool chained = std::any_of(instance->events().begin(), instance->events().end(),
        [&](const auto& event) { return event.template is<florr::world::event::LightningArc>() && event.entity == next; });
    check(chained == (gap < 300), "Lightning shares Battery's 300-unit edge-to-edge chain range");
  }
}

void egg_hatch_probability_position_and_target() {
  for (const auto egg_kind : {w::Mob::ant_egg, w::Mob::fire_ant_egg, w::Mob::termite_egg}) {
    auto instance = world();
    const auto baby_kind = egg_kind == w::Mob::fire_ant_egg ? w::Mob::fire_ant_baby
                           : egg_kind == w::Mob::termite_egg ? w::Mob::termite_baby : w::Mob::ant_baby;
    std::vector<core::EntityId> eggs;
    for (unsigned index = 0; index < 200; ++index) {
      const core::Vec2 center{500. + (index % 20) * 250., 500. + (index / 20) * 250.};
      const auto egg = instance->spawn_mob_from_catalog(egg_kind, w::Rarity::common, center);
      eggs.push_back(egg);
      projectile_hit(*instance, egg, 1e9);
    }
    instance->step(.001);
    std::vector<core::Vec2> centers;
    for (const auto& event : instance->events()) {
      if (event.template is<florr::world::event::Death>() && std::find(eggs.begin(), eggs.end(), event.entity) != eggs.end()) {
        centers.push_back(event.position);
      }
    }
    std::vector<std::pair<core::EntityId, double>> babies;
    const auto flower = instance->bodies().find(player(*instance).body)->position;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (!value || value->mob != baby_kind) continue;
      check(std::any_of(centers.begin(), centers.end(), [&](const auto center) {
              return (center - body.position).length() < 1e-6;
            }), "a defeated egg hatches at its exact center");
      check(instance->view(body.id)->mob_state & 1, "a newly hatched baby is already angry");
      babies.emplace_back(body.id, (body.position - flower).length());
    }
    check(babies.size() >= 8 && babies.size() <= 35,
          "every egg family rolls a ten-percent hatch chance instead of guaranteed hatching");
    steps(*instance, 10);
    unsigned chasing{};
    for (const auto& [id, distance] : babies) {
      if (const auto* body = instance->bodies().find(id);
          body && (body->position - flower).length() < distance - 5) ++chasing;
    }
    check(chasing == babies.size(), "all egg hatchlings chase the player who broke their egg");
  }
}

void crown_summon_and_mummy_totem_exclusion() {
  auto instance = world();
  petal(*instance, w::Petal::pharaoh_crown, {3065, 3000}, w::Rarity::unique);
  steps(*instance, 100);
  bool summoned{};
  for (const auto& body : instance->bodies().snapshot()) {
    const auto* value = instance->profile(body.id);
    if (!value || value->mob != w::Mob::beetle_mummy || !value->owner.valid()) continue;
    check(value->rarity == w::Rarity::ultra, "Unique Pharaoh Crown summons Ultra Mummy Beetles by default");
    summoned = true;
  }
  check(summoned, "Pharaoh Crown produces its summons");
  const auto totem = petal(*instance, w::Petal::totem, {3065, 3000});
  const auto mummy = instance->spawn_mob_from_catalog(w::Mob::beetle_mummy, w::Rarity::common,
                                                     {4000, 3000});
  projectile_hit(*instance, mummy, 1e9);
  steps(*instance, 50);
  check(instance->profile(totem)->petal_counter == 0,
        "Mummy Beetle deaths retain the existing Totem exclusion");
  const auto rock = instance->spawn_mob(w::Mob::rock, {4200, 3000}, 30, 10);
  projectile_hit(*instance, rock, 100);
  instance->step(.001);
  check(instance->profile(totem)->petal_counter == 1, "ordinary kills still add Totem stacks");
}

void defeated_summons_transfer_aggro_to_their_living_owner() {
  for (const auto kind : {w::Mob::ant_soldier}) {
    for (unsigned owner_state = 0; owner_state < 3; ++owner_state) {
      auto instance = world();
      const auto flower = player(*instance).body;
      const auto enemy = instance->spawn_mob(kind, {3300, 3000}, 15, 1e6);
      const auto summoned = instance->spawn_mob(w::Mob::beetle, {3305, 3000}, 15, 1e6);
      auto* ally = instance->profile(summoned);
      ally->owner = player(*instance).account;
      ally->owner_life = player(*instance).life;
      ally->petal = w::Petal::beetle_egg;
      ally->damage = 1;
      instance->profile(enemy)->damage = 0;
      instance->step(.001);
      check(instance->view(enemy)->mob_state & 1, "the enemy retaliates against a living summon");
      instance->bodies().find(flower)->position = {2300, 3000};
      instance->bodies().find(enemy)->position = {3300, 3000};
      instance->profile(enemy)->knockback = {};
      projectile_hit(*instance, summoned, 1e9, true);
      if (owner_state == 1) instance->profile(flower)->health = 0;
      if (owner_state == 2) instance->profile(flower)->status.invulnerable_until = 100;
      steps(*instance, 6);
      check(!instance->profile(summoned), "the defeated summon is removed");
      if (owner_state == 0) {
        check((instance->view(enemy)->mob_state & 1) &&
                  instance->bodies().find(enemy)->position.x < 3290,
              "both neutral and aggressive pursuers inherit the distant summon owner's target");
      } else {
        check(!(instance->view(enemy)->mob_state & 1),
              "a dead or invulnerable summon owner does not inherit aggro");
      }
    }
  }
}

void invulnerability_prevents_aggro() {
  for (const auto kind : {w::Mob::ant_soldier}) {
    for (const bool summon_attack : {false, true}) {
      auto instance = world();
      const auto flower = player(*instance).body;
      instance->profile(flower)->status.invulnerable_until = 100;
      const auto enemy = instance->spawn_mob(kind, {3250, 3000}, 15, 1e6);
      instance->profile(enemy)->damage = 0;
      if (summon_attack) {
        const auto summoned = instance->spawn_mob(w::Mob::beetle, {3255, 3000}, 15, 1e6);
        auto* ally = instance->profile(summoned);
        ally->owner = player(*instance).account;
        ally->owner_life = player(*instance).life;
        ally->damage = 1;
      } else {
        projectile_hit(*instance, enemy, 1);
      }
      instance->step(.001);
      check(!(instance->view(enemy)->mob_state & 1),
            "an invulnerable flower's damage and summons do not provoke nearby enemies");
      instance->profile(flower)->status.invulnerable_until = instance->elapsed() + .05;
      instance->bodies().find(enemy)->position = {3250, 3000};
      if (!summon_attack) projectile_hit(*instance, enemy, 1);
      instance->step(.05);
      check(instance->view(enemy)->mob_state & 1,
            "ordinary aggression resumes exactly when invulnerability ends");
      instance->profile(flower)->status.invulnerable_until = 100;
      instance->step(.05);
      check(!(instance->view(enemy)->mob_state & 1),
            "invulnerability also releases an existing hostile lock");
    }
  }

  auto instance = world();
  instance->profile(player(*instance).body)->status.invulnerable_until = 100;
  const auto rock = instance->spawn_mob(w::Mob::rock, {3100, 3000}, 15, 1e6);
  instance->profile(rock)->damage = 0;
  const auto uranium = instance->spawn_entity(w::EntityKind::petal, "test radiation",
      {3000, 3000}, 1, 100, player(*instance).account, player(*instance).life);
  auto* radiation = instance->profile(uranium);
  radiation->petal = w::Petal::uranium;
  radiation->effect_radius = 220;
  radiation->damage = 10;
  radiation->lifetime = instance->elapsed() + 10;
  steps(*instance, 20);
  check(instance->profile(rock)->health < 1e6 && !(instance->view(rock)->mob_state & 1),
        "forced radiation provocation also respects the owner's invulnerability");
  const auto burrow = instance->spawn_mob_from_catalog(w::Mob::fire_ant_burrow,
      w::Rarity::common, {3200, 3000});
  instance->step(.05);
  check(std::none_of(instance->events().begin(), instance->events().end(), [&](const auto& event) {
          return event.template is<w::event::MobBurrowTrigger>() && event.entity == burrow;
        }), "an invulnerable flower cannot trigger a Fire Ant Burrow");
  instance->profile(player(*instance).body)->status.invulnerable_until = 0;
  instance->step(.05);
  check(std::any_of(instance->events().begin(), instance->events().end(), [&](const auto& event) {
          return event.template is<w::event::MobBurrowTrigger>() && event.entity == burrow;
        }), "a Fire Ant Burrow can trigger after invulnerability ends");
}
void dust_fans_out_when_attacking() {
  w::Loadout equipment{};
  equipment[0] = {w::Petal::wing, w::Rarity::ultra};
  equipment[1] = {w::Petal::wing, w::Rarity::ultra};
  equipment[2] = {w::Petal::wing, w::Rarity::ultra};
  equipment[3] = {w::Petal::wing, w::Rarity::legendary};
  equipment[4] = {w::Petal::dust, w::Rarity::ultra};
  auto instance = world(equipment);
  auto rules = instance->combat_rules();
  rules.orbit_speed = .001;
  instance->set_combat_rules(rules);
  steps(*instance, 40);

  const auto dust_positions = [&] {
    std::vector<core::Vec2> positions;
    for (const auto& state : instance->petal_states()) {
      if (state.kind == w::Petal::dust) {
        const auto* body = instance->bodies().find(state.entity);
        check(body != nullptr, "every recharged Dust copy has a body");
        positions.push_back(body->position);
      }
    }
    return positions;
  };

  auto neutral = dust_positions();
  check(neutral.size() == 3, "Ultra Dust has three copies");
  for (std::size_t i = 0; i < neutral.size(); ++i) {
    for (std::size_t j = i + 1; j < neutral.size(); ++j) {
      check((neutral[i] - neutral[j]).length() < 35,
            "Dust copies clump together like Sand while neutral");
    }
  }

  instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
      {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit), 0, 0, 255, 1});
  steps(*instance, 60);
  auto attacking = dust_positions();
  check(attacking.size() == 3, "all three Dust copies remain active while attacking");
  for (std::size_t i = 0; i < attacking.size(); ++i) {
    for (std::size_t j = i + 1; j < attacking.size(); ++j) {
      check((attacking[i] - attacking[j]).length() > 90,
            "Dust copies fan out into separate orbit positions like Light while attacking");
    }
  }

  instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
      {2, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, 0, 255, 1});
  steps(*instance, 60);
  auto defending = dust_positions();
  for (std::size_t i = 0; i < defending.size(); ++i) {
    for (std::size_t j = i + 1; j < defending.size(); ++j) {
      check((defending[i] - defending[j]).length() < 35,
            "Dust copies re-clump together while defending");
    }
  }
}

void honey_attracts_mobs_across_range_and_pursuits() {
  w::Loadout equipment{};
  equipment[0] = {w::Petal::honey, w::Rarity::mythic};
  auto instance = world(equipment);
  const auto flower = player(*instance).body;
  // Ground Honey should still lure mobs even while the flower is briefly spawn-invulnerable.
  instance->profile(flower)->status.invulnerable_until = 100;
  steps(*instance, 12);
  instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
      {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit), 0, 0, 255, 1});
  instance->step(.05);
  const auto status = instance->petal_slot_status(player(*instance).life)[0];
  const auto honey = status.petals[0];
  check(honey.valid() && instance->profile(honey) && !instance->profile(honey)->orbit &&
            instance->profile(honey)->knockback.length() > 1000,
        "activated Honey throws outward radially like Web");
  check(instance->profile(honey)->effect_radius >= 2200,
        "ground Honey has a 2200-unit attraction radius");
  instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
      {2, sim::input_baseline_bit, 0, 0, 255, 1});
  steps(*instance, 25);
  const auto ground = instance->bodies().find(honey)->position;
  instance->bodies().find(flower)->position = ground + core::Vec2{1500, 0};

  // Mobs far beyond the old 1000-unit radius, including standoff/strafe, stationary-idle,
  // and previously uncalibrated mobs (ant_baby, ladybug_shiny), must approach Honey at full speed.
  const auto scorpion = instance->spawn_mob_from_catalog(
      w::Mob::scorpion, w::Rarity::common, ground + core::Vec2{0, 1500});
  const auto starfish = instance->spawn_mob_from_catalog(
      w::Mob::starfish, w::Rarity::common, ground + core::Vec2{750, 0});
  const auto crab = instance->spawn_mob_from_catalog(
      w::Mob::crab, w::Rarity::common, ground + core::Vec2{-400, 0});
  const auto baby_ant = instance->spawn_mob_from_catalog(
      w::Mob::ant_baby, w::Rarity::common, ground + core::Vec2{420, -420});
  const auto shiny_bug = instance->spawn_mob_from_catalog(
      w::Mob::ladybug_shiny, w::Rarity::common, ground + core::Vec2{-420, -420});
  const auto jellyfish = instance->spawn_mob_from_catalog(
      w::Mob::jellyfish, w::Rarity::common, ground + core::Vec2{0, -400});
  const auto square = instance->spawn_mob_from_catalog(
      w::Mob::square, w::Rarity::common, ground + core::Vec2{0, 200});
  for (const auto mob : {scorpion, starfish, crab, baby_ant, shiny_bug, jellyfish, square}) {
    instance->profile(mob)->damage = 0;
  }
  steps(*instance, 40);
  check((instance->bodies().find(scorpion)->position - ground).length() < 1100,
        "Scorpion is lured across the expanded 2200-unit radius");
  check((instance->bodies().find(starfish)->position - ground).length() < 550,
        "Starfish is attracted by Honey despite stationary idle behavior");
  check((instance->bodies().find(crab)->position - ground).length() < 200,
        "Crab walks directly to Honey instead of holding standoff");
  check((instance->bodies().find(baby_ant)->position - ground).length() < 150 &&
            (instance->bodies().find(shiny_bug)->position - ground).length() < 150,
        "Baby Ant and Shiny Ladybug chase Honey at full ~300 speed instead of 65");
  check((instance->view(jellyfish)->mob_state & 1) == 0,
        "Jellyfish remains immune to Honey");
  check((instance->view(square)->mob_state & 1) == 0,
        "Square remains immune to Honey");

  // Confirm 15s Honey immunity cadence: still attracted past 6s, immune after 15s.
  steps(*instance, 120);  // +6s (total 8s)
  check((instance->view(baby_ant)->mob_state & 1) != 0,
        "Honey lure persists past the old 6-second immunity cutoff");
  steps(*instance, 160);  // +8s (total 16s > 15s)
  check(std::any_of(instance->events().begin(), instance->events().end(), [&](const auto& event) {
          return event.template is<w::event::MobHoneyImmune>() && event.entity == baby_ant;
        }),
        "Honey immunity develops after 15 seconds of cumulative exposure");

  // Verify Web, Electric Web, Monstera, and Uranium respect A+B activation delay and throw outward.
  for (const auto kind : {w::Petal::web, w::Petal::electric_web, w::Petal::monstera, w::Petal::uranium}) {
    w::Loadout throw_eq{};
    throw_eq[0] = {kind, w::Rarity::common};
    auto w_throw = world(throw_eq);
    const auto entity = w_throw->petal_states().front().entity;
    w_throw->enqueue_input(
        core::ConnectionId(1), player(*w_throw).life,
        {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit), 0, 0, 255, 1});
    w_throw->step(.05);
    check(w_throw->profile(entity) && w_throw->profile(entity)->orbit,
          "throwable petal waits for its A+B activation delay before launching");
    steps(*w_throw, kind == w::Petal::uranium ? 28 : 8);
    const auto* prof = w_throw->profile(entity);
    check(prof && !prof->orbit &&
              (kind == w::Petal::web || kind == w::Petal::electric_web
                   ? prof->web_flight && prof->velocity.length() > 1000
                   : prof->knockback.length() > 1000),
          "throwable petal launches radially outward once A+B activation delay finishes");
  }

  // Verify Web, Electric Web, Monstera, Uranium, and Honey drop in place on Defend
  // instead of launching outward with the radial throw impulse.
  for (const auto kind : {w::Petal::web, w::Petal::electric_web, w::Petal::monstera,
                          w::Petal::uranium, w::Petal::honey}) {
    w::Loadout defend_eq{};
    defend_eq[0] = {kind, w::Rarity::common};
    auto w_defend = world(defend_eq);
    const auto entity = w_defend->petal_states().front().entity;
    w_defend->enqueue_input(
        core::ConnectionId(1), player(*w_defend).life,
        {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, 0, 255, 1});
    steps(*w_defend, kind == w::Petal::uranium ? 32 : 12);
    const auto* prof = w_defend->profile(entity);
    if (kind == w::Petal::web || kind == w::Petal::electric_web) {
      check(!prof || (!prof->orbit && prof->velocity.length() < 800),
            "defending with Web or Electric Web drops gently in place without outward fling");
    } else {
      check(prof && !prof->orbit && prof->knockback.length() < 800,
            "defending with Monstera, Uranium, or Honey drops gently in place without outward fling");
    }
  }
}

void carrot_radial_launch_range_and_bounces() {
  w::Loadout equipment{};
  equipment[0] = {w::Petal::carrot, w::Rarity::common};
  auto instance = world(equipment);
  const auto flower = player(*instance).body;
  steps(*instance, 12);
  const auto carrot = instance->petal_slot_status(player(*instance).life)[0].petals[0];
  check(carrot.valid() && instance->bodies().find(carrot) != nullptr, "Carrot materializes in orbit");
  const auto radial =
      core::normalized_or(instance->bodies().find(carrot)->position -
                              instance->bodies().find(flower)->position,
                          {1, 0}, 1e-9);
  const auto orbit_facing = instance->bodies().find(carrot)->facing;
  check(orbit_facing.dot(radial) > 0.9,
        "orbiting Carrot faces radially outward from the flower");

  // Aim mouse opposite to radial facing; Carrot must launch along its radial facing like Missile.
  const double opposite_angle = std::atan2(-radial.y, -radial.x);
  instance->enqueue_input(
      core::ConnectionId(1), player(*instance).life,
      {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit),
       opposite_angle, 0, 255, 1});
  instance->step(.05);
  check(instance->profile(carrot) && instance->profile(carrot)->kind == w::EntityKind::projectile,
        "Carrot launches its native body into a projectile");
  const auto launch_dir = core::normalized_or(instance->profile(carrot)->velocity, {1, 0}, 1e-9);
  check(launch_dir.dot(radial) > 0.9,
        "launched Carrot flies radially outward instead of turning toward mouse aim");
  const auto start_pos = instance->bodies().find(carrot)->position;
  // Place Carrot flying east in open space to confirm extended range > 1500 units.
  const auto center = instance->bodies().find(flower)->position;
  instance->bodies().find(carrot)->position = center;
  instance->profile(carrot)->projectile_heading = {1, 0};
  instance->profile(carrot)->velocity = {600, 0};
  instance->profile(carrot)->petal_projectile_inertia = {};
  steps(*instance, 50);
  check(instance->bodies().find(carrot) != nullptr &&
            (instance->bodies().find(carrot)->position.x - center.x) > 1400,
        "Carrot travels well past the old short range during its extended lifetime");
  (void)start_pos;

  // Test bouncing off a map boundary wall cleanly.
  const auto bounds = instance->map().bounds();
  const auto near_right = core::Vec2{bounds.max_x - 50, center.y};
  instance->bodies().find(carrot)->position = near_right;
  instance->profile(carrot)->previous_position = near_right;
  instance->profile(carrot)->projectile_heading = {1, 0};
  instance->profile(carrot)->velocity = {600, 0};
  instance->profile(carrot)->petal_projectile_inertia = {};
  instance->profile(carrot)->lifetime = 2.0;
  steps(*instance, 3);
  check(instance->profile(carrot) && instance->profile(carrot)->projectile_heading.x < -0.9 &&
            instance->bodies().find(carrot)->facing.x < -0.9,
        "Carrot bounces off walls and flips its velocity and facing");

  // Test bouncing off a mob without instantly dying to 10x multihit.
  const auto mob = instance->spawn_mob_from_catalog(w::Mob::ladybug, w::Rarity::common,
                                                    center + core::Vec2{300, 0});
  instance->profile(mob)->damage = 10;
  instance->profile(mob)->health = 200;
  instance->profile(mob)->max_health = 200;
  const auto carrot_start = center + core::Vec2{260, 0};
  instance->bodies().find(carrot)->position = carrot_start;
  instance->profile(carrot)->previous_position = carrot_start;
  instance->profile(carrot)->projectile_heading = {1, 0};
  instance->profile(carrot)->velocity = {600, 0};
  instance->profile(carrot)->petal_projectile_inertia = {};
  instance->profile(carrot)->health = 18;
  instance->profile(carrot)->max_health = 18;
  instance->profile(carrot)->lifetime = 2.0;
  instance->step(.05);
  check(instance->profile(carrot) && instance->profile(carrot)->health > 0 &&
            instance->profile(carrot)->projectile_heading.x < -0.5,
        "Carrot survives single contact hit and bounces off a mob");
}

void grapes_and_peas_cluster_defend_and_poison() {
  // Normal orbit must show all 4 clustered copies spread around the slot orbit point.
  for (const auto kind : {w::Petal::peas, w::Petal::grapes}) {
    w::Loadout equipment{};
    equipment[0] = {kind, w::Rarity::common};
    auto instance = world(equipment);
    steps(*instance, 12);
    const auto status = instance->petal_slot_status(player(*instance).life)[0];
    std::vector<core::Vec2> positions;
    for (std::size_t i = 0; i < 4; ++i) {
      check(status.petals[i].valid() && instance->bodies().find(status.petals[i]) != nullptr,
            "Peas/Grapes materialize all four orbiting copies in normal state");
      positions.push_back(instance->bodies().find(status.petals[i])->position);
    }
    double min_gap = 1e9;
    for (std::size_t i = 0; i < positions.size(); ++i) {
      for (std::size_t j = i + 1; j < positions.size(); ++j) {
        min_gap = std::min(min_gap, (positions[i] - positions[j]).length());
      }
    }
    check(min_gap > 5.0, "Peas/Grapes orbiting copies are spread into a cluster instead of stacked");
  }

  // Grapes must fire on defend AND inflict poison damage on hit.
  w::Loadout equipment{};
  equipment[0] = {w::Petal::grapes, w::Rarity::common};
  auto instance = world(equipment);
  steps(*instance, 12);
  instance->enqueue_input(
      core::ConnectionId(1), player(*instance).life,
      {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit), 0, 0, 255, 1});
  instance->step(.05);
  std::vector<core::EntityId> shots;
  for (const auto& entity : instance->visible_entities()) {
    if (entity.kind == w::EntityKind::projectile && entity.petal == w::Petal::grapes) {
      shots.push_back(entity.id);
    }
  }
  check(shots.size() == 4, "Grapes launches four projectiles when defending");
  check(instance->profile(shots.front())->poison_on_hit > 30.0 &&
            instance->profile(shots.front())->poison_seconds > 0.5,
        "launched Grapes carries exported poison_per_second and poison_duration_seconds");

  const auto target = instance->spawn_mob_from_catalog(w::Mob::rock, w::Rarity::common,
                                                       instance->bodies().find(player(*instance).body)->position +
                                                           core::Vec2{400, 0});
  instance->profile(target)->damage = 0;
  instance->profile(target)->armor = 0;
  instance->profile(target)->health = 1000;
  instance->profile(target)->max_health = 1000;
  const auto hit_pos = instance->bodies().find(target)->position;
  instance->bodies().find(shots.front())->position = hit_pos;
  instance->profile(shots.front())->previous_position = hit_pos;
  instance->profile(shots.front())->velocity = {};
  instance->step(.05);
  check(instance->profile(target)->status.poisoned(instance->elapsed()),
        "Grapes projectile inflicts poison status on hit");
  const double after_hit_hp = instance->profile(target)->health;
  steps(*instance, 15);
  check(instance->profile(target)->health < after_hit_hp - 15.0,
        "Grapes poison deals sustained poison damage over its duration");
}

void status_corrupted_players_pvp_without_corruption_petal() {
  auto make_coop = [](w::Loadout first_eq = {}, w::Loadout second_eq = {}) {
    auto instance = world(first_eq, {}, 0, "garden");
    instance->set_squad_handler([](core::AccountId) {
      return std::vector{core::AccountId(1), core::AccountId(2)};
    });
    instance->enqueue_loadout(core::AccountId(2), second_eq);
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    for (const auto body : {p1, p2}) {
      instance->profile(body)->status.invulnerable_until = 0;
      instance->profile(body)->armor = 0;
    }
    return instance;
  };
  auto collide_and_damage = [](w::WorldInstance& instance) {
    const auto p1 = instance.players().find_account(core::AccountId(1))->body;
    const auto p2 = instance.players().find_account(core::AccountId(2))->body;
    instance.bodies().find(p1)->position = {3000, 3000};
    instance.profile(p1)->previous_position = {3000, 3000};
    instance.bodies().find(p2)->position = {3025, 3000};
    instance.profile(p2)->previous_position = {3025, 3000};
    const double hp1 = instance.profile(p1)->health;
    const double hp2 = instance.profile(p2)->health;
    instance.step(.05);
    return std::pair{hp1 - instance.profile(p1)->health, hp2 - instance.profile(p2)->health};
  };

  // 1. Two status-corrupted players (e.g. Gambler aura) PvP each other on cooperative maps.
  {
    auto instance = make_coop();
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    instance->profile(p1)->status.corrupted_until = instance->elapsed() + 10;
    instance->profile(p2)->status.corrupted_until = instance->elapsed() + 10;
    const auto [d1, d2] = collide_and_damage(*instance);
    check(d1 > 0 && d2 > 0,
          "two status-corrupted players can PvP each other even on cooperative maps");
  }
  // 2. One status-corrupted player and one normal player cannot PvP.
  {
    auto instance = make_coop();
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    instance->profile(p1)->status.corrupted_until = instance->elapsed() + 10;
    const auto [d1, d2] = collide_and_damage(*instance);
    check(d1 == 0 && d2 == 0,
          "a status-corrupted player cannot PvP a non-corrupted player");
  }
  // 3. Two players with Corruption petal equipped (no Gambler status) must NOT PvP.
  {
    w::Loadout corr{};
    corr[0] = {w::Petal::corruption, w::Rarity::ultra};
    auto instance = make_coop(corr, corr);
    const auto [d1, d2] = collide_and_damage(*instance);
    check(d1 == 0 && d2 == 0,
          "players corrupted only by the Corruption petal cannot PvP each other");
  }
  // 4. One status-corrupted player and one Corruption-petal player must NOT PvP.
  {
    w::Loadout corr{};
    corr[0] = {w::Petal::corruption, w::Rarity::ultra};
    auto instance = make_coop({}, corr);
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    instance->profile(p1)->status.corrupted_until = instance->elapsed() + 10;
    const auto [d1, d2] = collide_and_damage(*instance);
    check(d1 == 0 && d2 == 0,
          "Corruption petal does not opt a player into status-corrupted PvP");
  }
}

void duplicator_split_petals_apply_effects() {
  const w::TalentSet super_dup{85, 90, 91};
  // 1. Lentil split 1 -> 2 doubles petal attraction range.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::lentil, w::Rarity::ultra};
    auto single = world(loadout);
    auto duplicated = world(loadout, super_dup);
    const double one = single->player_stats(player(*single).life).petal_attraction;
    const double two = duplicated->player_stats(player(*duplicated).life).petal_attraction;
    check(one > 0 && std::abs(two - one * 2.0) < 1e-6,
          "Duplicated Lentil doubles petal attraction range");
  }
  // 2. Faster split 1 -> 2 doubles orbit speed bonus.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::faster, w::Rarity::ultra};
    auto single = world(loadout);
    auto duplicated = world(loadout, super_dup);
    const double one = single->player_stats(player(*single).life).orbit_speed_multiplier - 1.0;
    const double two =
        duplicated->player_stats(player(*duplicated).life).orbit_speed_multiplier - 1.0;
    check(one > 0 && std::abs(two - one * 2.0) < 1e-6,
          "Duplicated Faster doubles orbit speed bonus");
  }
  // 3. Leaf split 1 -> 2 doubles equipped healing rate.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::leaf, w::Rarity::common};
    auto single = world(loadout);
    auto duplicated = world(loadout, super_dup);
    steps(*single, 40);
    steps(*duplicated, 40);
    const auto single_body = player(*single).body;
    const auto dup_body = player(*duplicated).body;
    single->profile(single_body)->health = 50;
    duplicated->profile(dup_body)->health = 50;
    single->step(.05);
    duplicated->step(.05);
    const double healed_one = single->profile(single_body)->health - 50;
    const double healed_two = duplicated->profile(dup_body)->health - 50;
    check(healed_one > 0 && std::abs(healed_two - healed_one * 2.0) < 1e-4,
          "Duplicated Leaf heals at twice the single-copy rate");
  }
  // 4. Lotus split 1 -> 2 doubles poison negation budget.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::lotus, w::Rarity::common};
    auto single = world(loadout);
    auto duplicated = world(loadout, super_dup);
    steps(*single, 60);
    steps(*duplicated, 60);
    const auto one_neg = single->player_stats(player(*single).life).poison_negation_per_second;
    const auto two_neg =
        duplicated->player_stats(player(*duplicated).life).poison_negation_per_second;
    check(one_neg > 0 && std::abs(two_neg - one_neg * 2.0) < 1e-6,
          "Duplicated Lotus doubles poison negation stat");
    const auto sb = player(*single).body;
    const auto db = player(*duplicated).body;
    const double start_hp = single->profile(sb)->max_health;
    single->profile(sb)->health = start_hp;
    duplicated->profile(db)->health = start_hp;
    single->profile(sb)->status.poison_dps = one_neg * 2.5;
    single->profile(sb)->status.poison_until = single->elapsed() + 2.0;
    duplicated->profile(db)->status.poison_dps = one_neg * 2.5;
    duplicated->profile(db)->status.poison_until = duplicated->elapsed() + 2.0;
    single->step(.05);
    duplicated->step(.05);
    const double lost_one = start_hp - single->profile(sb)->health;
    const double lost_two = start_hp - duplicated->profile(db)->health;
    check(lost_one > lost_two && std::abs((lost_one - lost_two) - one_neg * 0.05) < 1e-4,
          "Duplicated Lotus copies each absorb their own poison DPS budget");
  }
  // 5. Triangle split 1 -> 2 grants the second Triangle bonus damage.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::triangle, w::Rarity::common};
    auto duplicated = world(loadout, super_dup);
    steps(*duplicated, 60);
    auto rules = duplicated->combat_rules();
    rules.orbit_speed = .001;
    duplicated->set_combat_rules(rules);
    const auto tri = duplicated->petal_states().front().entity;
    check(tri.valid(), "Duplicated Triangle finishes recharging");
    const auto pos = duplicated->bodies().find(tri)->position;
    const auto target = duplicated->spawn_mob(w::Mob::rock, pos, 50, 1e6);
    duplicated->profile(target)->armor = 0;
    duplicated->profile(target)->damage = 0;
    const auto& row = *catalog()->petal(w::Petal::triangle).rarities[w::Rarity::common];
    const double expected =
        row.attributes.at("triangle_base_damage") + row.attributes.at("triangle_bonus_damage");
    duplicated->step(.05);
    double dealt = 0;
    for (const auto& event : duplicated->events()) {
      const auto* change = event.get<w::event::HealthChange>();
      if (event.entity == target && change && change->hit.source.entity == tri &&
          change->delta < 0) {
        dealt = -change->delta;
        break;
      }
    }
    check(std::abs(dealt - expected) < 1e-4,
          "Duplicated Triangle counts its split copy toward bonus damage");
  }
}

void wild_sandstorm_wanders_randomly_and_super_pulls() {
  // 1. Wild Sandstorm periodically changes heading instead of flying straight forever.
  {
    auto instance = world();
    const auto storm = instance->spawn_mob_from_catalog(
        w::Mob::sandstorm, w::Rarity::common, {4500, 4500});
    instance->profile(storm)->max_health = instance->profile(storm)->health = 1e6;
    instance->profile(storm)->damage = 0;
    unsigned heading_changes = 0;
    core::Vec2 last_window_dir{};
    core::Vec2 window_start = instance->bodies().find(storm)->position;
    for (int window = 0; window < 8; ++window) {
      steps(*instance, 20);  // 1.0s
      const auto* body = instance->bodies().find(storm);
      check(body != nullptr, "Wild Sandstorm remains alive while wandering");
      const auto now = body->position;
      const auto dir = core::normalized_or(now - window_start, {1, 0}, 1e-9);
      if (window > 0 && dir.dot(last_window_dir) < 0.85) {
        ++heading_changes;
      }
      last_window_dir = dir;
      window_start = now;
    }
    check(heading_changes >= 2,
          "Wild Sandstorm periodically changes its wandering heading");
  }
  // 2. Super+ wild Sandstorm pulls nearby players and movable mobs, not petals or stationary mobs;
  //    Soil increases mass to resist the pull; Ultra Sandstorm does not pull.
  {
    auto instance = world();
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 100;
    instance->bodies().find(flower)->position = {3400, 3000};
    const auto petal_id = petal(*instance, w::Petal::basic, {3465, 3000});
    const auto beetle = instance->spawn_mob_from_catalog(
        w::Mob::beetle, w::Rarity::common, {3000, 3400});
    const auto rock = instance->spawn_mob_from_catalog(
        w::Mob::rock, w::Rarity::common, {3000, 2600});
    const auto storm = instance->spawn_mob(w::Mob::sandstorm, {3000, 3000}, 100, 1e9);
    instance->profile(storm)->rarity = w::Rarity::super;
    instance->profile(storm)->damage = 0;
    instance->profile(beetle)->damage = 0;
    instance->profile(beetle)->max_health = instance->profile(beetle)->health = 1e6;
    const auto rock_start = instance->bodies().find(rock)->position;
    steps(*instance, 6);
    check(instance->bodies().find(flower)->position.x < 3380,
          "Super Sandstorm pulls nearby player inward");
    check(instance->profile(beetle) && instance->profile(beetle)->knockback.y < -10,
          "Super Sandstorm pulls nearby movable mob inward");
    check(instance->bodies().find(rock)->position == rock_start &&
              instance->profile(rock)->knockback == core::Vec2{},
          "Super Sandstorm does not pull stationary immovable mobs");
    check(instance->profile(petal_id) && instance->profile(petal_id)->knockback == core::Vec2{},
          "Super Sandstorm does not pull petals");
  }
  {
    w::Loadout soil_loadout{};
    soil_loadout[0] = {w::Petal::soil, w::Rarity::ultra};
    auto bare = world();
    auto heavy = world(soil_loadout);
    bare->bodies().find(player(*bare).body)->position = {3400, 3000};
    heavy->bodies().find(player(*heavy).body)->position = {3400, 3000};
    const auto s1 = bare->spawn_mob(w::Mob::sandstorm, {3000, 3000}, 100, 1e9);
    const auto s2 = heavy->spawn_mob(w::Mob::sandstorm, {3000, 3000}, 100, 1e9);
    bare->profile(s1)->rarity = w::Rarity::super;
    heavy->profile(s2)->rarity = w::Rarity::super;
    bare->step(.05);
    heavy->step(.05);
    const double bare_pull = -bare->profile(player(*bare).body)->knockback.x;
    const double heavy_pull = -heavy->profile(player(*heavy).body)->knockback.x;
    check(bare_pull > 50 && heavy_pull > 0 && heavy_pull < bare_pull * 0.6,
          "Soil reduces Super Sandstorm pull acceleration on heavier flowers");
  }
  {
    auto instance = world();
    const auto flower = player(*instance).body;
    instance->bodies().find(flower)->position = {3400, 3000};
    const auto storm = instance->spawn_mob(w::Mob::sandstorm, {3000, 3000}, 100, 1e9);
    instance->profile(storm)->rarity = w::Rarity::ultra;
    instance->step(.05);
    check(instance->profile(flower)->knockback == core::Vec2{},
          "Ultra Sandstorm does not pull nearby players");
  }
}

void super_bush_summons_diverse_ultra_jungle_mobs() {
  auto instance = world();
  instance->profile(player(*instance).body)->status.invulnerable_until = 1000;
  const auto bush = instance->spawn_mob(w::Mob::bush, {3200, 3200}, 80, 1e9);
  instance->profile(bush)->rarity = w::Rarity::super;
  instance->profile(bush)->armor = 0;
  std::set<w::Mob> seen_species;
  for (int wave = 0; wave < 25; ++wave) {
    // Keep damaging the Bush and clearing earlier summons so multiple summon rolls occur.
    for (const auto& entity : instance->visible_entities()) {
      if (entity.kind == w::EntityKind::mob && entity.id != bush) {
        check(entity.rarity == w::Rarity::ultra,
              "Super Bush summons Ultra jungle mobs");
        seen_species.insert(entity.mob);
        instance->erase_entity(entity.id);
      }
    }
    projectile_hit(*instance, bush, 100);
    steps(*instance, 22);
  }
  for (const auto& entity : instance->visible_entities()) {
    if (entity.kind == w::EntityKind::mob && entity.id != bush) {
      check(entity.rarity == w::Rarity::ultra, "Super Bush summons Ultra jungle mobs");
      seen_species.insert(entity.mob);
    }
  }
  check(seen_species.size() >= 3,
        "Super Bush summons multiple Jungle mob species instead of only Firefly");
  for (const auto kind : seen_species) {
    check(kind == w::Mob::firefly || kind == w::Mob::leafbug || kind == w::Mob::mantis ||
              kind == w::Mob::termite_soldier || kind == w::Mob::wasp,
          "Super Bush only summons its configured Jungle species");
  }
}
}  // namespace

void summon_and_mecha_missile_prioritize_player_nearest() {
  // 1. Summon prefers a mob closer to the owner flower over one closer to the summon itself.
  {
    auto instance = world();
    const auto owner = player(*instance);
    const auto center = instance->bodies().find(owner.body)->position;
    const auto summon = instance->spawn_mob_from_catalog(w::Mob::ant_soldier, w::Rarity::common,
                                                         center + core::Vec2{300, 0});
    instance->profile(summon)->owner = owner.account;
    instance->profile(summon)->owner_life = owner.life;
    instance->profile(summon)->damage = 0;
    const auto near_owner = instance->spawn_mob_from_catalog(
        w::Mob::fire_ant_soldier, w::Rarity::common, center + core::Vec2{-150, 0});
    const auto near_summon = instance->spawn_mob_from_catalog(
        w::Mob::fire_ant_soldier, w::Rarity::common, center + core::Vec2{380, 0});
    instance->profile(near_owner)->damage = instance->profile(near_summon)->damage = 0;
    const double before_x = instance->bodies().find(summon)->position.x;
    instance->step(.05);
    instance->step(.05);
    check(instance->bodies().find(summon)->position.x < before_x,
          "summon moves left toward the hostile mob closer to its owner instead of the mob closer to itself");
  }

  // 2. Guided Mecha Missile steers toward the mob closest to its owner flower,
  //    not a distant mob closer to the missile body.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::mecha_missile, w::Rarity::rare};
    loadout[1] = {w::Petal::mecha_antennae, w::Rarity::rare};
    auto instance = world(loadout);
    steps(*instance, 12);
    const auto owner = player(*instance);
    const auto center = instance->bodies().find(owner.body)->position;
    const auto missile_id = instance->petal_states().front().entity;
    instance->bodies().find(missile_id)->position = center + core::Vec2{260, 0};
    instance->profile(missile_id)->orbit_velocity = {};
    const auto near_owner = instance->spawn_mob(w::Mob::rock, center + core::Vec2{-120, 0}, 20, 1e6);
    const auto near_missile = instance->spawn_mob(w::Mob::rock, center + core::Vec2{360, 0}, 20, 1e6);
    instance->profile(near_owner)->damage = instance->profile(near_missile)->damage = 0;
    instance->enqueue_input(core::ConnectionId(1), owner.life,
                            {1, sim::input_attack_bit, 0, 0, 255, 1});
    instance->step(.05);
    instance->step(.05);
    // Missile started at +260 moving right; steering toward near_owner (-120) must pull velocity leftward.
    const auto* launched = instance->profile(missile_id);
    check(launched && launched->homing && launched->velocity.x < 1000,
          "Mecha Missile prioritizes steering toward the mob closest to the player");
  }
}

void players_do_not_collide_near_portals() {
  auto map = w::GardenMap::load_from_text(R"({
    "schema":"world.compiled-map/1","mapId":"garden","source":{"sha256":"test"},
    "grid":{"width":100,"height":100,"tileWidth":64},
    "bounds":{"minX":0,"minY":0,"maxX":6400,"maxY":6400},
    "playableRegion":{"minX":0,"minY":0,"maxX":6400,"maxY":6400},
    "spawn":[3000,3000],"collision":[],"spawnAreas":[],"checkpoints":[],
    "warps":[{"id":"w1","name":"to_desert","kind":"warp","x":1500,"y":1500,"map":"desert","warpPoint":"from_garden",
              "shape":{"kind":"point","points":[[1500,1500]]}}],
    "respawnAreas":[]
  })");
  auto instance = std::make_unique<w::WorldInstance>(core::WorldInstanceId(95), std::move(map), 7, catalog());
  instance->enqueue_loadout(core::AccountId(1), {});
  instance->enqueue_loadout(core::AccountId(2), {});
  instance->enqueue_join(core::AccountId(1), core::ConnectionId(1));
  instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
  instance->enqueue_fixture("empty");
  instance->step(.05);
  const auto p1 = instance->players().find_account(core::AccountId(1))->body;
  const auto p2 = instance->players().find_account(core::AccountId(2))->body;

  // Near the portal (within 260 units of {1500, 1500}), overlapping players do not push each other.
  instance->bodies().find(p1)->position = {1520, 1500};
  instance->bodies().find(p2)->position = {1530, 1500};
  instance->profile(p1)->knockback = instance->profile(p2)->knockback = {};
  instance->step(.05);
  check(std::abs((instance->bodies().find(p2)->position - instance->bodies().find(p1)->position).x - 10) < 1e-6,
        "players near a portal pass through each other without collision separation");

  // Away from portals, overlapping players still collide and separate normally.
  instance->bodies().find(p1)->position = {3000, 3000};
  instance->bodies().find(p2)->position = {3010, 3000};
  instance->profile(p1)->knockback = instance->profile(p2)->knockback = {};
  instance->step(.05);
  check((instance->bodies().find(p2)->position - instance->bodies().find(p1)->position).length() > 15,
        "players away from portals still collide and separate normally");
}

void missile_auto_aim_leads_moving_targets_and_pvp() {
  const auto find_petal = [](const w::WorldInstance& instance, w::Petal kind) {
    for (const auto& s : instance.petal_states()) {
      if (s.owner_life == player(instance).life && s.kind == kind && s.entity.valid()) {
        return s.entity;
      }
    }
    return core::EntityId{};
  };
  for (const auto kind : {w::Petal::missile, w::Petal::magic_missile}) {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::magic_cactus, w::Rarity::common};
    loadout[1] = {kind, w::Rarity::common};
    auto instance = world(loadout, {}, 100);
    // Decoy player south of the beetle so the beetle moves perpendicular (+y) to player 1.
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto decoy_body = instance->players().find_account(core::AccountId(2))->body;
    instance->bodies().find(decoy_body)->position = {3565, 3350};
    instance->profile(decoy_body)->status.invulnerable_until = 0;

    // Place a moving hostile Beetle at 500 units (beyond the old 340 limit) and a closer side mob.
    const auto mover = instance->spawn_mob_from_catalog(w::Mob::beetle, w::Rarity::common, {3565, 2980});
    instance->profile(mover)->health = instance->profile(mover)->max_health = 1e6;
    const auto side = instance->spawn_mob_from_catalog(w::Mob::rock, w::Rarity::common, {3065, 2920});
    instance->profile(side)->health = instance->profile(side)->max_health = 1e6;

    steps(*instance, 12);
    const auto id = find_petal(*instance, kind);
    check(id.valid(), "Missile variant spawns into its slot");
    const auto owner_pos = instance->bodies().find(player(*instance).body)->position;
    const auto launch_point = owner_pos + core::Vec2{65, 0};
    instance->bodies().find(id)->position = launch_point;
    instance->profile(id)->orbit_velocity = {};
    const auto target_before = instance->bodies().find(mover)->position;
    check(target_before.y > 2990, "moving Beetle actually travels south toward decoy before launch");

    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0.0, 0.0});
    instance->step(.05);
    const auto* shot = instance->bodies().find(id);
    check(shot && instance->profile(id)->kind == w::EntityKind::projectile,
          "Missile variant launches as a projectile");
    const auto direct = core::normalized_or(target_before - launch_point, {1, 0}, 1e-9);
    check(shot->facing.x > 0.5 && shot->facing.y > direct.y + 0.05,
          "Missile auto-aim locks beyond 340 units and leads moving mob ahead of current position");
  }

  // Edge distance: a giant Super mob centered beyond 1000 units whose hitbox edge is within 1000.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::missile, w::Rarity::common};
    auto instance = world(loadout);
    steps(*instance, 12);
    const auto id = find_petal(*instance, w::Petal::missile);
    const auto owner_pos = instance->bodies().find(player(*instance).body)->position;
    const auto launch_point = owner_pos + core::Vec2{65, 0};
    instance->bodies().find(id)->position = launch_point;
    instance->profile(id)->orbit_velocity = {};
    const auto giant = instance->spawn_mob(w::Mob::rock, launch_point + core::Vec2{1150, 180}, 350, 1e6);
    instance->profile(giant)->rarity = w::Rarity::super;
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0.0, 0.0});
    instance->step(.05);
    const auto expected = core::normalized_or(core::Vec2{1150, 180}, {1, 0}, 1e-9);
    check((instance->bodies().find(id)->facing - expected).length() < 1e-4,
          "Missile auto-aim measures target edge distance so large Super mobs within range still lock");
  }

  // PvP enemy flower moving perpendicular in Hel: Missile locks onto and leads the enemy player.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::missile, w::Rarity::common};
    auto instance = world(loadout, {}, 0, "hel");
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto enemy_life = instance->players().find_account(core::AccountId(2))->life;
    const auto enemy_body = instance->players().find_account(core::AccountId(2))->body;
    instance->profile(enemy_body)->status.invulnerable_until = 0;
    const auto owner_pos = instance->bodies().find(player(*instance).body)->position;
    const auto launch_point = owner_pos + core::Vec2{65, 0};
    instance->bodies().find(enemy_body)->position = launch_point + core::Vec2{450, 0};
    steps(*instance, 12);
    const auto id = find_petal(*instance, w::Petal::missile);
    check(id.valid(), "Hel Missile spawns into its slot");
    instance->bodies().find(id)->position = launch_point;
    instance->profile(id)->orbit_velocity = {};
    // Enemy moves south (+y) at full speed on the same tick Player 1 fires Missile.
    instance->enqueue_input(core::ConnectionId(2), enemy_life,
                            {1, 0, std::numbers::pi * 0.5, 100.0});
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0.0, 0.0});
    instance->step(.05);
    const auto* shot = instance->bodies().find(id);
    const auto enemy_pos = instance->bodies().find(enemy_body)->position;
    const auto direct = core::normalized_or(enemy_pos - launch_point, {1, 0}, 1e-9);
    check(shot && shot->facing.x > 0.5 && shot->facing.y > direct.y + 0.05,
          "Missile auto-aim locks onto and leads moving PvP enemy players");
  }
}

void compass_ignores_super_and_eternal_target_dummies() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::compass, w::Rarity::super};
  auto instance = world(loadout);
  const auto owner_pos = instance->bodies().find(player(*instance).body)->position;

  // Spawn closer Super and Eternal Target Dummies (clear of flower radius) plus a farther real Super Rock.
  const auto super_dummy = instance->spawn_entity(w::EntityKind::mob, "Target Dummy",
                                                  owner_pos + core::Vec2{600, 0}, 344.5, 1e10);
  instance->profile(super_dummy)->map_object = w::MapObjectKind::target_dummy;
  instance->profile(super_dummy)->rarity = w::Rarity::super;
  const auto eternal_dummy = instance->spawn_entity(w::EntityKind::mob, "Target Dummy",
                                                    owner_pos + core::Vec2{0, 600}, 477.0, 1e10);
  instance->profile(eternal_dummy)->map_object = w::MapObjectKind::target_dummy;
  instance->profile(eternal_dummy)->rarity = w::Rarity::eternal;
  const auto real_super = instance->spawn_mob(w::Mob::rock, owner_pos + core::Vec2{0, -1500}, 100, 1e6);
  instance->profile(real_super)->rarity = w::Rarity::super;

  steps(*instance, 45);
  core::EntityId compass_id{};
  for (const auto& s : instance->petal_states()) {
    if (s.owner_life == player(*instance).life && s.kind == w::Petal::compass && s.entity.valid()) {
      compass_id = s.entity;
    }
  }
  check(compass_id.valid(), "Super Compass spawns");
  const auto facing_real = instance->bodies().find(compass_id)->facing;
  check((facing_real - core::Vec2{0, -1}).length() < 1e-4,
        "Compass ignores closer Super and Eternal Target Dummies and points to real Super mob");

  // Remove the real Super mob; with only Target Dummies left, Compass must spin randomly instead of locking.
  instance->profile(real_super)->health = 0;
  steps(*instance, 45);
  const auto first_idle = instance->bodies().find(compass_id)->facing;
  steps(*instance, 45);
  const auto second_idle = instance->bodies().find(compass_id)->facing;
  check((first_idle - core::Vec2{1, 0}).length() > 1e-3 &&
            (first_idle - core::Vec2{0, 1}).length() > 1e-3 &&
            (first_idle - second_idle).length() > 1e-3,
        "Compass does not lock onto Super or Eternal Target Dummies when no real Super mob exists");
}

void jungle_spawns_eternal_target_dummy_above_super() {
  const auto jungle = std::make_shared<const w::GardenMap>(w::GardenMap::load(
      std::string(WORLD_SOURCE_ROOT) + "/data/maps/world/jungle.compiled.json"));
  w::WorldInstance instance(core::WorldInstanceId(99), jungle, 42, catalog());
  for (int i = 0; i < 40; ++i) {
    instance.step(.05);
    const auto entities = instance.visible_entities();
    if (std::ranges::any_of(entities, [](const auto& e) {
          return e.map_object == w::MapObjectKind::target_dummy && e.rarity == w::Rarity::eternal;
        })) {
      break;
    }
  }
  const auto entities = instance.visible_entities();
  const w::WorldEntityView* super_dummy = nullptr;
  const w::WorldEntityView* eternal_dummy = nullptr;
  for (const auto& entity : entities) {
    if (entity.map_object != w::MapObjectKind::target_dummy) continue;
    if (entity.rarity == w::Rarity::super) super_dummy = &entity;
    if (entity.rarity == w::Rarity::eternal) eternal_dummy = &entity;
  }
  check(super_dummy != nullptr && eternal_dummy != nullptr,
        "Jungle spawns both the original Super Target Dummy and the new Eternal Target Dummy");
  check(eternal_dummy->position.y < super_dummy->position.y &&
            std::abs(eternal_dummy->position.x - 24550.0) < 1e-6 &&
            std::abs(eternal_dummy->position.y - 11920.0) < 1e-6,
        "Eternal Target Dummy spawns directly above Super Target Dummy at the calibrated coordinates");
  const double edge_gap = (eternal_dummy->position - super_dummy->position).length() -
                          eternal_dummy->radius - super_dummy->radius;
  check(edge_gap > 1950.0 && edge_gap < 2050.0,
        "Eternal-to-Super Target Dummy edge spacing matches the Ultra-to-Super spacing");
  const auto* eternal_profile = instance.profile(eternal_dummy->id);
  check(eternal_profile && std::abs(eternal_dummy->radius - 477.0) < 1e-6 &&
            eternal_profile->armor == 583.0 && eternal_profile->damage == 65610.0 &&
            eternal_profile->max_health == 10'000'000'000.0 &&
            w::client_entity_type(eternal_dummy->kind, eternal_dummy->petal, eternal_dummy->mob,
                                  eternal_dummy->map_object) == 57 &&
            !jungle->blocked(eternal_dummy->position, eternal_dummy->radius),
        "Eternal Target Dummy uses 18x radius, Eternal stats, native dummy kind 57, and clear wall bounds");
  const auto rare = instance.rare_mobs();
  check(std::ranges::none_of(rare, [&](const auto& entry) {
          return entry.id == eternal_dummy->id || entry.id == super_dummy->id;
        }),
        "Target Dummies are excluded from rare_mobs tracking");
  const auto chat = instance.take_chat_events();
  check(std::ranges::none_of(chat, [](const auto& event) {
          return std::holds_alternative<w::MobSpawnAnnouncement>(event);
        }),
        "Spawning Target Dummies never emits a Super/Eternal spawn announcement");
}

void egg_break_near_wall_and_random_mob_facing() {
  // 1. Naturally spawned Shells (and other ecology mobs) must not all face {1, 0}.
  {
    auto map = w::GardenMap::load_from_text(
        R"({"schema":"world.compiled-map/1","mapId":"shell-facing",
            "source":{"sha256":"shell-facing"},
            "grid":{"width":20,"height":20,"tileWidth":256},
            "bounds":{"minX":0,"minY":0,"maxX":5120,"maxY":5120},
            "playableRegion":{"minX":0,"minY":0,"maxX":5120,"maxY":5120},
            "spawn":[2500,2500],"collision":[],"checkpoints":[],"warps":[],
            "spawnAreas":[{"id":"shells","points":[[200,200],[4900,200],[4900,4900],[200,4900]],
                           "shape":{"kind":"rectangle","points":[[200,200],[4900,200],[4900,4900],[200,4900]]},
                           "mobs":"shell","density":2,"difficulty":0,"team":0,"extraSpawnDelay":0}],
            "respawnAreas":[{"x":2400,"y":2400,"width":200,"height":200,"center":[2500,2500],
                            "shape":{"kind":"rectangle","points":[[2400,2400],[2600,2400],[2600,2600],[2400,2600]]}}]})");
    w::WorldInstance instance(core::WorldInstanceId(298), std::move(map), 17, catalog());
    instance.step(.05);
    std::vector<core::Vec2> facings;
    for (const auto& body : instance.bodies().snapshot()) {
      const auto* prof = instance.profile(body.id);
      if (prof && prof->kind == w::EntityKind::mob && prof->mob == w::Mob::shell) {
        facings.push_back(body.facing);
      }
    }
    check(facings.size() >= 4, "ecology map must spawn multiple Shells");
    bool varied = false;
    for (std::size_t i = 1; i < facings.size(); ++i) {
      if ((facings[i] - facings[0]).length() > 0.1) {
        varied = true;
        break;
      }
    }
    check(varied, "naturally spawned Shells must start with randomized facing directions");
  }

  // 2. An Egg breaking while its orbiting position pokes into a wall clamps back
  // along owner->egg instead of silently failing to hatch.
  {
    auto map = w::GardenMap::load_from_text(
        R"({"schema":"world.compiled-map/1","mapId":"egg-wall",
            "source":{"sha256":"egg-wall"},
            "grid":{"width":20,"height":20,"tileWidth":256},
            "bounds":{"minX":0,"minY":0,"maxX":5120,"maxY":5120},
            "playableRegion":{"minX":0,"minY":0,"maxX":5120,"maxY":5120},
            "spawn":[2500,2500],
            "collision":[[[2600,0],[5120,0],[5120,5120],[2600,5120]]],
            "spawnAreas":[],"checkpoints":[],"warps":[],
            "respawnAreas":[{"x":2400,"y":2400,"width":150,"height":200,"center":[2500,2500],
                            "shape":{"kind":"rectangle","points":[[2400,2400],[2550,2400],[2550,2600],[2400,2600]]}}]})");
    w::WorldInstance instance(core::WorldInstanceId(299), std::move(map), 11, catalog());
    w::Loadout eq{};
    eq[0] = {w::Petal::beetle_egg, w::Rarity::common};
    instance.enqueue_loadout(core::AccountId(1), eq);
    instance.enqueue_join(core::AccountId(1), core::ConnectionId(1));
    instance.enqueue_fixture("empty");
    instance.step(.05);
    const auto p = *instance.players().find_account(core::AccountId(1));
    instance.bodies().find(p.body)->position = {2520, 2500};
    instance.profile(p.body)->previous_position = {2520, 2500};
    const auto egg = instance.petal_states().front().entity;
    check(egg.valid(), "Beetle Egg must spawn");
    // Place the Egg inside the wall on the east side and break it.
    instance.bodies().find(egg)->position = {2620, 2500};
    instance.profile(egg)->health = 0;
    instance.step(.05);
    bool hatched = false;
    for (const auto& body : instance.bodies().snapshot()) {
      const auto* prof = instance.profile(body.id);
      if (prof && prof->kind == w::EntityKind::mob && prof->owner == core::AccountId(1) &&
          prof->mob == w::Mob::beetle) {
        hatched = true;
        check(!instance.map().mob_blocked(body.position, prof->radius) &&
                  body.position.x > 2500 && body.position.x < 2600,
              "Wall-clamped Egg hatchling must spawn near the wall edge rather than disappearing");
      }
    }
    check(hatched, "Breaking an Egg against a wall edge must still hatch its summon");
  }
}

void relic_aura_appearance_and_unique_corruption_pvp() {
  const auto make_coop = [](std::initializer_list<std::pair<unsigned, w::Loadout>> players) {
    auto it = players.begin();
    auto instance = world(it->second, {}, 0, "garden");
    for (++it; it != players.end(); ++it) {
      instance->enqueue_loadout(core::AccountId(it->first), it->second);
      instance->enqueue_join(core::AccountId(it->first), core::ConnectionId(it->first));
    }
    instance->step(.05);
    for (const auto& [acc, _] : players) {
      const auto p = instance->players().find_account(core::AccountId(acc))->body;
      instance->profile(p)->status.invulnerable_until = 0;
      instance->profile(p)->armor = 0;
    }
    return instance;
  };

  // 1. Eternal & Unique Relic tint nearby allies (flags & 128) within 2000 units; Super does not.
  for (const auto rarity : {w::Rarity::super, w::Rarity::eternal, w::Rarity::unique}) {
    w::Loadout relic_eq{};
    relic_eq[0] = {w::Petal::relic, rarity};
    auto instance = make_coop({{1, relic_eq}, {2, {}}, {3, {}}});
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    const auto p3 = instance->players().find_account(core::AccountId(3))->body;
    instance->bodies().find(p1)->position = {2000, 3000};
    instance->bodies().find(p2)->position = {3500, 3000};  // 1500 <= 2000
    instance->bodies().find(p3)->position = {4500, 3000};  // 2500 > 2000
    instance->step(.05);
    const bool expect_aura = rarity >= w::Rarity::eternal;
    check(((instance->view(p1)->appearance_flags & 128u) != 0),
          "Relic wearer always shows Relic tint");
    check(((instance->view(p2)->appearance_flags & 128u) != 0) == expect_aura,
          "Nearby ally gets Relic tint from Eternal/Unique Relic, not Super Relic");
    check(((instance->view(p3)->appearance_flags & 128u) == 0),
          "Ally beyond 2000 units does not get Relic tint");
  }

  // 2. Eternal Corruption MUST NOT corrupt nearby players or enable PvP.
  {
    w::Loadout et_corr{};
    et_corr[0] = {w::Petal::corruption, w::Rarity::eternal};
    auto instance = make_coop({{1, et_corr}, {2, et_corr}, {3, {}}});
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    const auto p3 = instance->players().find_account(core::AccountId(3))->body;
    instance->bodies().find(p1)->position = {3000, 3000};
    instance->bodies().find(p2)->position = {3030, 3000};
    instance->bodies().find(p3)->position = {3300, 3000};
    const double hp1 = instance->profile(p1)->health;
    const double hp2 = instance->profile(p2)->health;
    instance->step(.05);
    check(instance->profile(p1)->health == hp1 && instance->profile(p2)->health == hp2,
          "Eternal Corruption must NOT enable PvP between wearers");
    check(instance->profile(p3)->status.corrupted_until <= instance->elapsed(),
          "Eternal Corruption must NOT corrupt nearby players");
  }

  // 3. Unique Corruption corrupts nearby players (within 1200) and enables PvP between
  //    wearer & corrupted bystanders, as well as between two corrupted bystanders.
  {
    w::Loadout q_corr{};
    q_corr[0] = {w::Petal::corruption, w::Rarity::unique};
    auto instance = make_coop({{1, q_corr}, {2, {}}, {3, {}}, {4, {}}});
    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    const auto p3 = instance->players().find_account(core::AccountId(3))->body;
    const auto p4 = instance->players().find_account(core::AccountId(4))->body;
    instance->bodies().find(p1)->position = {2000, 3000};
    instance->bodies().find(p2)->position = {2500, 3000};  // within 1200
    instance->bodies().find(p3)->position = {2520, 3000};  // touching p2, within 1200 of p1
    instance->bodies().find(p4)->position = {4500, 3000};  // outside 1200
    for (const auto body : {p1, p2, p3, p4}) {
      instance->profile(body)->status.corrupted_until = 0;
      instance->profile(body)->status.corrupted_duration = 0;
    }
    const double before_hp2 = instance->profile(p2)->health;
    const double before_hp3 = instance->profile(p3)->health;
    instance->step(.05);
    check(instance->profile(p2)->status.corrupted_until > instance->elapsed() &&
              instance->profile(p3)->status.corrupted_until > instance->elapsed() &&
              (instance->view(p2)->appearance_flags & 512u) != 0 &&
              instance->profile(p4)->status.corrupted_until <= instance->elapsed(),
          "Unique Corruption corrupts nearby players within 1200 units and spares distant players");
    check(instance->profile(p2)->health < before_hp2 && instance->profile(p3)->health < before_hp3,
          "Two bystanders corrupted by Unique Corruption can PvP each other");
    // Now collide Unique Corruption wearer (p1) directly with corrupted bystander (p2).
    const double hp1 = instance->profile(p1)->health;
    const double hp2 = instance->profile(p2)->health;
    instance->bodies().find(p2)->position = {2030, 3000};
    instance->step(.05);
    check(instance->profile(p1)->health < hp1 && instance->profile(p2)->health < hp2,
          "Unique Corruption wearer and corrupted bystander can PvP each other");
  }
}

void moth_attracted_by_bulb_approaches_even_when_damaged() {
  // 1. Moth lured by active Bulb keeps approaching even after taking damage from the player,
  //    and resumes fleeing once Bulb is removed.
  {
    w::Loadout equipment{};
    equipment[0] = {w::Petal::bulb, w::Rarity::epic};
    equipment[1] = {w::Petal::missile, w::Rarity::epic};
    auto instance = world(equipment);
    steps(*instance, 65);  // let Bulb and Missile fully reload & activate
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto flower_pos = [&] { return instance->bodies().find(flower)->position; };
    const auto moth = instance->spawn_mob_from_catalog(
        w::Mob::moth, w::Rarity::epic, flower_pos() + core::Vec2{420, 0});
    instance->profile(moth)->max_health = instance->profile(moth)->health = 50000;
    instance->profile(moth)->armor = 0;
    instance->profile(moth)->damage = 0;
    // Wait for Bulb taunt tick; Moth starts approaching the player.
    steps(*instance, 22);
    const double after_lure =
        (instance->bodies().find(moth)->position - flower_pos()).length();
    check(after_lure < 410.0,
          "Active Bulb lures Moth toward the flower before taking damage");
    // Fire Missile while staying stationary (aimDistance = 0) and hit Moth directly.
    instance->enqueue_input(
        core::ConnectionId(1), player(*instance).life,
        {1, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_attack_bit), 0, 0, 0, 1});
    instance->step(.05);
    instance->enqueue_input(
        core::ConnectionId(1), player(*instance).life,
        {2, static_cast<std::uint8_t>(sim::input_baseline_bit), 0, 0, 0, 1});
    bool launched_missile = false;
    for (const auto& entity : instance->visible_entities()) {
      if (entity.kind == w::EntityKind::projectile && entity.petal == w::Petal::missile) {
        launched_missile = true;
        const auto pos = instance->bodies().find(moth)->position;
        instance->bodies().find(entity.id)->position = pos;
        instance->profile(entity.id)->previous_position = pos;
        instance->profile(entity.id)->velocity = {};
      }
    }
    check(launched_missile, "Player launched Missile to damage Moth");
    const double hp_before = instance->profile(moth)->health;
    instance->step(.05);
    check(instance->profile(moth)->health < hp_before,
          "Player projectile damaged Moth while Bulb was equipped");
    // Place Moth at 400 units from the flower (inside Epic Bulb radius) and step: must approach!
    const auto reset_pos = flower_pos() + core::Vec2{400, 0};
    instance->bodies().find(moth)->position = reset_pos;
    instance->profile(moth)->previous_position = reset_pos;
    instance->profile(moth)->knockback = {};
    check(instance->player_attracts_with_bulb(player(*instance).life, reset_pos,
                                              instance->profile(moth)->radius),
          "Epic Bulb attracts Moth at 400 units");
    steps(*instance, 12);
    const double dist_with_bulb =
        (instance->bodies().find(moth)->position - flower_pos()).length();
    check(dist_with_bulb < 340.0,
          ("Damaged Moth keeps approaching the player while attracted by an active Bulb (dist=" +
           std::to_string(dist_with_bulb) + ")").c_str());
    // Unequip Bulb: previously damaged Moth must immediately flee away.
    instance->enqueue_loadout(core::AccountId(1), {});
    steps(*instance, 12);
    const double dist_without_bulb =
        (instance->bodies().find(moth)->position - flower_pos()).length();
    check(dist_without_bulb > dist_with_bulb + 40.0,
          ("Damaged Moth resumes fleeing once the player removes Bulb (before=" +
           std::to_string(dist_with_bulb) + ", after=" + std::to_string(dist_without_bulb) + ")").c_str());
  }
  // 2. High-rarity Bulb retains Moth lock beyond fallback 550 aggro radius.
  {
    w::Loadout equipment{};
    equipment[0] = {w::Petal::bulb, w::Rarity::ultra};
    auto instance = world(equipment);
    steps(*instance, 25);
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto flower_pos = instance->bodies().find(flower)->position;
    const auto moth = instance->spawn_mob_from_catalog(
        w::Mob::moth, w::Rarity::epic, flower_pos + core::Vec2{750, 0});
    instance->profile(moth)->damage = 0;
    steps(*instance, 30);
    const double dist = (instance->bodies().find(moth)->position - flower_pos).length();
    check(dist < 700.0,
          "High-rarity Bulb attracts and retains Moth beyond 550 units");
  }
}

void ghost_requires_matching_goggles_for_combat_and_collision() {
  const auto test_goggles = [](std::optional<w::Rarity> goggles_rarity, bool expect_hit) {
    w::Loadout equipment{};
    equipment[0] = {w::Petal::basic, w::Rarity::ultra};
    equipment[1] = {w::Petal::uranium, w::Rarity::common};
    if (goggles_rarity) {
      equipment[2] = {w::Petal::goggles, *goggles_rarity};
    }
    auto instance = world(equipment);
    steps(*instance, 70);  // finish reloads & Uranium activation
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto flower_pos = instance->bodies().find(flower)->position;
    // Place Rare Ghost overlapping the flower and orbiting Basic / Uranium.
    const auto ghost = instance->spawn_mob_from_catalog(
        w::Mob::ghost, w::Rarity::rare, flower_pos + core::Vec2{10, 0});
    instance->profile(ghost)->max_health = instance->profile(ghost)->health = 50000;
    const auto summon = instance->spawn_mob_from_catalog(
        w::Mob::ant_soldier, w::Rarity::epic, flower_pos + core::Vec2{20, 0});
    instance->profile(summon)->owner = core::AccountId(1);
    instance->profile(summon)->owner_life = player(*instance).life;
    instance->profile(summon)->max_health = instance->profile(summon)->health = 50000;

    const double ghost_hp_before = instance->profile(ghost)->health;
    const auto events_before = instance->event_cursor();
    steps(*instance, 10);
    const auto* ghost_after = instance->profile(ghost);
    bool ghost_hit_flower = false;
    for (const auto& event : instance->events()) {
      if (event.sequence <= events_before || event.entity != flower) continue;
      const auto* change = event.get<w::event::HealthChange>();
      if (change && change->delta < 0 && change->hit.source.entity == ghost) {
        ghost_hit_flower = true;
      }
    }
    if (!expect_hit) {
      check(ghost_after && ghost_after->health == ghost_hp_before,
            "Player without sufficient Goggles cannot damage Ghost (body/petal/uranium/summon)");
      check(!ghost_hit_flower && ghost_after->knockback.length() < 1e-6,
            "Ghost passes through and does not collide with players lacking sufficient Goggles");
      check(ghost_after->invisible,
            "Uranium/poison must not strip Ghost's invisibility");
    } else {
      check(!ghost_after || ghost_after->health < ghost_hp_before,
            "Player with matching or higher Goggles can damage Ghost");
    }
  };
  test_goggles(std::nullopt, false);
  test_goggles(w::Rarity::common, false);
  test_goggles(w::Rarity::rare, true);
  test_goggles(w::Rarity::ultra, true);
}

void corrupted_moon_pvp_and_plank_bonus() {
  // 1. Under Corruption PvP (Unique Corruption aura), enemy Moon is in the body
  //    grid and breakable by orbiting petals (including Plank 20x), missiles,
  //    and lightning, even when the Moon owner stands outside flower aura range.
  w::Loadout attacker_loadout{};
  attacker_loadout[0] = {w::Petal::corruption, w::Rarity::unique};
  auto instance = world(attacker_loadout);
  const auto attacker_flower = player(*instance).body;
  instance->profile(attacker_flower)->status.invulnerable_until = 0;

  instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
  instance->step(.01);
  const auto* defender = instance->players().find_account(core::AccountId(2));
  check(defender != nullptr, "defender joined");
  const auto defender_flower = defender->body;
  instance->profile(defender_flower)->status.invulnerable_until = 0;

  // Park defender's flower far away (>1200) while placing Moon within Unique
  // Corruption aura range and overlapping attacker's Plank.
  const auto attacker_pos = instance->bodies().find(attacker_flower)->position;
  instance->bodies().find(defender_flower)->position = attacker_pos + core::Vec2{1600, 0};
  const auto moon_pos = attacker_pos + core::Vec2{120, 0};
  const auto plank_id = instance->spawn_petal_from_catalog(
      player(*instance).life, w::Petal::plank, w::Rarity::ultra, moon_pos, 120, 0);
  const auto moon_id = instance->spawn_petal_from_catalog(
      defender->life, w::Petal::moon, w::Rarity::ultra, moon_pos, 120, 0);
  check(moon_id.valid() && plank_id.valid(), "both Moon and Plank spawned");

  const double moon_hp_before = instance->profile(moon_id)->health;
  const double plank_base_dmg = instance->profile(plank_id)->damage;
  // Step once to apply Unique Corruption aura via Moon's proximity and resolve contact.
  instance->step(.02);
  if (auto* moon_body = instance->bodies().find(moon_id)) {
    if (const auto* plank_body = instance->bodies().find(plank_id)) {
      moon_body->position = plank_body->position;
      instance->profile(moon_id)->previous_position = plank_body->position;
      instance->step(.02);
    }
  }
  const auto* moon_after = instance->profile(moon_id);
  const double moon_hp_after = moon_after ? moon_after->health : 0.0;
  check(moon_hp_before - moon_hp_after >= plank_base_dmg * 19.0,
        "Plank deals 20x damage to enemy Moon under Unique Corruption PvP even when defender flower is far away");

  // 2. Lightning petal can also trigger on and damage enemy Moon under Corruption PvP.
  {
    w::Loadout l_attacker{};
    l_attacker[0] = {w::Petal::corruption, w::Rarity::unique};
    auto l_world = world(l_attacker);
    const auto l_att_flower = player(*l_world).body;
    l_world->profile(l_att_flower)->status.invulnerable_until = 0;
    const auto l_att_pos = l_world->bodies().find(l_att_flower)->position;
    l_world->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    l_world->step(.01);
    const auto* def = l_world->players().find_account(core::AccountId(2));
    l_world->profile(def->body)->status.invulnerable_until = 0;
    l_world->bodies().find(def->body)->position = l_att_pos + core::Vec2{1600, 0};
    const auto l_pos = l_att_pos + core::Vec2{120, 0};
    const auto l_light = l_world->spawn_petal_from_catalog(
        player(*l_world).life, w::Petal::lightning, w::Rarity::ultra, l_pos, 120, 0);
    const auto l_moon = l_world->spawn_petal_from_catalog(
        def->life, w::Petal::moon, w::Rarity::ultra, l_pos, 120, 0);
    check(l_moon.valid() && l_light.valid(), "Lightning and Moon spawned");
    const double before = l_world->profile(l_moon)->health;
    l_world->step(.02);
    if (l_world->profile(l_light) && l_world->profile(l_moon)) {
      l_world->bodies().find(l_moon)->position = l_world->bodies().find(l_light)->position;
      l_world->profile(l_moon)->previous_position = l_world->bodies().find(l_light)->position;
      l_world->step(.02);
    }
    const auto* after = l_world->profile(l_moon);
    check(!after || after->health < before,
          "Lightning petal hits and damages enemy Moon under Corruption PvP");
  }
}

void corrupted_digger_becomes_red_hostile_and_damageable() {
  // 1. Uncorrupted Digger stays friendly (mob_state & 4 == 0) and blocks player damage.
  {
    w::Loadout normal_loadout{};
    normal_loadout[0] = {w::Petal::basic, w::Rarity::ultra};
    auto instance = world(normal_loadout);
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto pos = instance->bodies().find(flower)->position;
    const auto digger = instance->spawn_mob_from_catalog(
        w::Mob::digger, w::Rarity::epic, pos + core::Vec2{200, 0});
    instance->profile(digger)->digger_owner = core::AccountId(1);
    instance->profile(digger)->digger_owner_life = player(*instance).life;
    steps(*instance, 2);
    check(!instance->profile(digger)->corrupted_digger &&
              (instance->view(digger)->mob_state & 4) == 0,
          "Digger stays uncorrupted when owner does not equip Corruption");
    const double before = instance->profile(digger)->health;
    projectile_hit(*instance, digger, 5000);
    instance->step(.001);
    check(instance->profile(digger)->health > before - 500,
          "Uncorrupted Digger blocks player projectile damage");
  }

  // 2. When the Digger's owner equips Corruption of ANY rarity (e.g. Common),
  //    the Digger turns into a red Corrupted Digger (mob_state & 4 != 0),
  //    becomes attackable by players, and targets flowers/mobs.
  for (const auto corr_rarity : {w::Rarity::common, w::Rarity::ultra, w::Rarity::eternal}) {
    w::Loadout corr_loadout{};
    corr_loadout[0] = {w::Petal::corruption, corr_rarity};
    auto instance = world(corr_loadout);
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto pos = instance->bodies().find(flower)->position;
    const auto digger = instance->spawn_mob_from_catalog(
        w::Mob::digger, w::Rarity::epic, pos + core::Vec2{220, 0});
    instance->profile(digger)->digger_owner = core::AccountId(1);
    instance->profile(digger)->digger_owner_life = player(*instance).life;
    steps(*instance, 3);
    check(instance->profile(digger)->corrupted_digger,
          "Digger corrupts when its owner equips Corruption of any rarity");
    check((instance->view(digger)->mob_state & 4) != 0,
          "Corrupted Digger sets native wire mob_state bit 2 (4) for red appearance");
    check(w::is_hostile_mob_body(*instance->profile(digger)),
          "Corrupted Digger is hostile and targetable by players");
    const double before = instance->profile(digger)->health;
    projectile_hit(*instance, digger, 5000);
    instance->step(.001);
    check(!instance->profile(digger) || instance->profile(digger)->health <= before - 4000,
          "Corrupted Digger takes full damage from players");
    // Also verify it actively pursues the player flower.
    const double start_dist = (instance->bodies().find(digger)->position - pos).length();
    steps(*instance, 12);
    const double end_dist = (instance->bodies().find(digger)->position - pos).length();
    check(end_dist < start_dist - 10.0,
          "Corrupted Digger actively chases flowers");
  }
}

void corruption_cancels_bandage_locks_unique_and_converts_beetles() {
  // 1. Equipping ANY rarity Corruption while Bandage Undead immediately cancels undead and kills.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::bandage, w::Rarity::ultra};
    auto instance = world(loadout);
    steps(*instance, 80);
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    instance->profile(flower)->health = 1;
    projectile_hit(*instance, flower, 1e6, true);
    instance->step(.05);
    check(instance->profile(flower)->status.undead(instance->elapsed()),
          "fatal damage with Bandage enters Undead state");
    loadout[1] = {w::Petal::corruption, w::Rarity::ultra};
    instance->enqueue_loadout(core::AccountId(1), loadout);
    instance->step(.05);
    check(player(*instance).phase == sim::PlayerPhase::dead,
          "equipping any Corruption while Bandage Undead immediately cancels undead and kills");
  }
  // 2. Unique Corruption aura cancels another player's active Bandage Undead immediately.
  {
    w::Loadout victim_loadout{};
    victim_loadout[0] = {w::Petal::bandage, w::Rarity::ultra};
    auto instance = world(victim_loadout);
    steps(*instance, 80);
    const auto victim_body = player(*instance).body;
    const auto pos = instance->bodies().find(victim_body)->position;
    instance->profile(victim_body)->status.invulnerable_until = 0;
    instance->profile(victim_body)->health = 1;
    projectile_hit(*instance, victim_body, 1e6, true);
    instance->step(.05);
    check(instance->profile(victim_body)->status.undead(instance->elapsed()),
          "victim enters Bandage Undead before aura");
    w::Loadout aura_loadout{};
    aura_loadout[0] = {w::Petal::corruption, w::Rarity::unique};
    instance->enqueue_loadout(core::AccountId(2), aura_loadout);
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto* holder = instance->players().find_account(core::AccountId(2));
    instance->bodies().find(holder->body)->position = pos + core::Vec2{120, 0};
    instance->step(.05);
    check(player(*instance).phase == sim::PlayerPhase::dead,
          "Unique Corruption aura immediately cancels nearby Bandage Undead and kills victim");
  }
  // 3. Unique Corruption can be equipped mid-run and locks its active slot while alive,
  // whereas Eternal/Ultra stay unlockable.
  {
    w::Loadout q_loadout{};
    q_loadout[2] = {w::Petal::basic, w::Rarity::common};
    auto instance = world(q_loadout);
    check(instance->locked_equipment_slots(core::AccountId(1)).empty(),
          "Basic slot is unlocked before equipping Unique Corruption");
    q_loadout[2] = {w::Petal::corruption, w::Rarity::unique};
    instance->enqueue_loadout(core::AccountId(1), q_loadout);
    // Same-tick pre-apply lock blocks immediate rapid unequip, while apply_pending_loadouts
    // still commits the new Unique Corruption into slot 2!
    const auto pending_locked = instance->locked_equipment_slots(core::AccountId(1));
    check(std::ranges::find(pending_locked, 2) != pending_locked.end(),
          "pending Unique Corruption equip immediately reports slot locked");
    instance->step(.05);
    const auto* committed = instance->loadout(core::AccountId(1));
    check(committed && (*committed)[2].kind == w::Petal::corruption &&
              (*committed)[2].rarity == w::Rarity::unique,
          "equipping Unique Corruption into an existing slot commits cleanly");
    const auto locked = instance->locked_equipment_slots(core::AccountId(1));
    check(std::ranges::find(locked, 2) != locked.end(),
          "Unique Corruption locks its active slot while alive");
    // Attempting to unequip after it is active is blocked by apply_pending_loadouts.
    q_loadout[2] = {};
    instance->enqueue_loadout(core::AccountId(1), q_loadout);
    instance->step(.05);
    const auto* still_locked = instance->loadout(core::AccountId(1));
    check(still_locked && (*still_locked)[2].kind == w::Petal::corruption &&
              (*still_locked)[2].rarity == w::Rarity::unique,
          "active Unique Corruption cannot be unequipped while alive");
    w::Loadout et_loadout{};
    et_loadout[2] = {w::Petal::corruption, w::Rarity::eternal};
    auto other = world(et_loadout);
    check(other->locked_equipment_slots(core::AccountId(1)).empty(),
          "non-Unique Corruption does not lock its equipment slot");
  }
  // 4. Equipping and unequipping Corruption dynamically converts alive summoned Beetles.
  {
    w::Loadout egg_loadout{};
    egg_loadout[0] = {w::Petal::beetle_egg, w::Rarity::ultra};
    auto instance = world(egg_loadout);
    steps(*instance, 2);
    const auto egg = instance->petal_states().front().entity;
    check(egg.valid(), "Beetle Egg materializes before hatching");
    instance->profile(egg)->health = 0;
    steps(*instance, 2);
    core::EntityId summoned;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (value && value->kind == w::EntityKind::mob && value->owner == core::AccountId(1) &&
          value->mob == w::Mob::beetle) {
        summoned = body.id;
        break;
      }
    }
    check(summoned.valid(), "Beetle Egg summons a normal Beetle without Corruption");
    egg_loadout[1] = {w::Petal::corruption, w::Rarity::ultra};
    instance->enqueue_loadout(core::AccountId(1), egg_loadout);
    instance->step(.05);
    check(instance->profile(summoned) &&
              instance->profile(summoned)->mob == w::Mob::beetle_hel,
          "equipping Corruption converts living summoned Beetles into Hel Beetles");
    egg_loadout[1] = {};
    instance->enqueue_loadout(core::AccountId(1), egg_loadout);
    instance->step(.05);
    check(instance->profile(summoned) &&
              instance->profile(summoned)->mob == w::Mob::beetle,
          "unequipping Corruption converts living summoned Hel Beetles back into normal Beetles");
  }
}

void bandage_dead_clears_skin_and_effect_after_unrevivable() {
  w::Loadout loadout{};
  loadout[0] = {w::Petal::bandage, w::Rarity::common};
  auto instance = world(loadout);
  steps(*instance, 80);
  const auto flower = player(*instance).body;
  instance->profile(flower)->status.invulnerable_until = 0;
  instance->profile(flower)->health = 1;
  projectile_hit(*instance, flower, 1e6, true);
  instance->step(.05);
  check(instance->profile(flower)->status.undead(instance->elapsed()),
        "Common Bandage activates Undead state");
  // Let Bandage Undead expire into death.
  steps(*instance, 60);
  check(player(*instance).phase == sim::PlayerPhase::dead,
        "player dies when Bandage Undead duration expires");
  const auto during = instance->view(flower);
  check(during && (during->appearance_flags & 32768u) != 0 && (during->effect_flags & 20u) == 20u,
        "dead Bandage flower displays purple unrevivable skin and effect while blocked");
  // Advance past the unrevivable duration (Common Bandage = 30s).
  steps(*instance, 620);
  const auto after = instance->view(flower);
  check(after && (after->appearance_flags & 32768u) == 0 && (after->effect_flags & 20u) == 0,
        "dead Bandage flower clears BOTH skin and effect bits after unrevivable timer expires");
}

void square_and_crown_summon_caps_prevent_infinite_summon() {
  // 1. Square holds reload while its 1 summon is alive and never infinitely summons.
  {
    w::Loadout loadout{};
    loadout[0] = {w::Petal::square, w::Rarity::common};
    auto instance = world(loadout);
    steps(*instance, 160);
    std::vector<core::EntityId> squares;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (value && value->kind == w::EntityKind::mob && value->owner == core::AccountId(1) &&
          value->mob == w::Mob::square) {
        squares.push_back(body.id);
      }
    }
    check(squares.size() == 1, "Square summons at most one Square per slot while alive");
    // Advance past Common Square's 60s reload while its summon is still alive: must stay at 1!
    steps(*instance, 1300);
    std::size_t still_count = 0;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (value && value->kind == w::EntityKind::mob && value->owner == core::AccountId(1) &&
          value->mob == w::Mob::square) {
        ++still_count;
      }
    }
    check(still_count == 1, "Square must hold reload instead of infinitely summoning");
    // Defeat the Square; slot must then reload (60s) and summon a replacement.
    instance->erase_entity(squares.front());
    steps(*instance, 1300);
    std::size_t replaced = 0;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (value && value->kind == w::EntityKind::mob && value->owner == core::AccountId(1) &&
          value->mob == w::Mob::square) {
        ++replaced;
      }
    }
    check(replaced == 1, "Square resumes reloading and summons a replacement after its summon dies");
  }
  // 2. Pharaoh Crown respects live crown_summon_rarity tuning and maxAliveSummons cap.
  {
    auto instance = world();
    auto tuning = instance->gameplay_tuning();
    tuning.crown_summon_rarity = 7;  // Super
    instance->set_gameplay_tuning(tuning);
    petal(*instance, w::Petal::pharaoh_crown, {3065, 3000}, w::Rarity::unique);
    steps(*instance, 40);
    std::size_t mummies = 0;
    for (const auto& body : instance->bodies().snapshot()) {
      const auto* value = instance->profile(body.id);
      if (value && value->mob == w::Mob::beetle_mummy && value->owner == core::AccountId(1)) {
        check(value->rarity == w::Rarity::super,
              "Pharaoh Crown respects live crown_summon_rarity GameplayTuning");
        ++mummies;
      }
    }
    check(mummies >= 1 && mummies <= 6, "Pharaoh Crown stays within maxAliveSummons cap");
  }
}

void physics_orbit_moon_mass_and_moon_ygg_distant_revive() {
  // 1. Pure original nonlinear orbit spring stays stable across dt=0.01/0.03/0.05 at tuned
  // attraction strength, reduces far trailing vs legacy 1.0/5.0, and extends briskly.
  for (const auto [scale, max_factor] :
       std::array<std::pair<double, double>, 3>{{{1.0, 7.5}, {1.8, 12.0}, {5.0, 40.0}}}) {
    for (const double dt : {0.01, 0.03, 0.05}) {
      core::Vec2 pos{0, 0};
      core::Vec2 vel{0, 0};
      const core::Vec2 target{400, 0};
      const int ticks = static_cast<int>(std::round(2.5 / dt));
      for (int i = 0; i < ticks; ++i) {
        pos = w::advance_orbit_spring(pos, target, vel, dt, scale, max_factor);
        const double dist = (target - pos).length();
        check(std::isfinite(dist) && dist < 500.0,
              "tuned orbit spring must never diverge wildly");
      }
      check((target - pos).length() < 5.0, "tuned orbit spring converges tightly onto target");
    }
  }
  {
    // Raising max_factor (1.0/7.5 vs 1.0/5.0) must accelerate far-distance snap-back without
    // artificial braking; raising attraction_scale (1.8/12.0) must cut high-Faster lag substantially.
    const auto after_far_steps = [](double scale, double max_factor) {
      core::Vec2 pos{0, 0};
      core::Vec2 vel{0, 0};
      for (int t = 0; t < 3; ++t) {
        pos = w::advance_orbit_spring(pos, {300, 0}, vel, 0.03, scale, max_factor);
      }
      return pos.x;
    };
    check(after_far_steps(1.0, 7.5) > after_far_steps(1.0, 5.0) + 20.0,
          "higher max attraction factor must pull far-trailing petals back faster");
    const auto measure_lag = [](double scale, double max_factor) {
      core::Vec2 pos{65, 0};
      core::Vec2 vel{0, 0};
      double flower_x = 0.0;
      double angle = 0.0;
      double max_lag = 0.0;
      constexpr double dt = 0.03;
      for (int t = 1; t <= 100; ++t) {
        flower_x += 700.0 * dt;
        angle += 20.0 * dt;
        const core::Vec2 target{flower_x + 65.0 * std::cos(angle), 65.0 * std::sin(angle)};
        pos = w::advance_orbit_spring(pos, target, vel, dt, scale, max_factor);
        if (t > 20) max_lag = std::max(max_lag, (target - pos).length());
      }
      return max_lag;
    };
    const double legacy_lag = measure_lag(1.0, 5.0);
    const double boosted_lag = measure_lag(1.8, 12.0);
    check(boosted_lag < legacy_lag * 0.65,
          "higher attraction scale must substantially reduce fast-moving Faster lag");
  }
  {
    // Attack extension (65 -> 130 and 65 -> 280) must open at least as fast as legacy 1.0/5.0.
    for (const double target_r : {130.0, 280.0}) {
      const auto measure_reach = [&](double scale, double max_factor) {
        core::Vec2 pos{65, 0};
        core::Vec2 vel{0, 0};
        constexpr double dt = 0.03;
        for (int t = 1; t <= 20; ++t) {
          pos = w::advance_orbit_spring(pos, {target_r, 0}, vel, dt, scale, max_factor);
          if (pos.x >= 65.0 + (target_r - 65.0) * 0.9) return t;
        }
        return 999;
      };
      const int legacy_ticks = measure_reach(1.0, 5.0);
      const int tuned_ticks = measure_reach(1.0, 7.5);
      check(tuned_ticks <= legacy_ticks,
            "tuned orbit spring must extend petals at least as fast as legacy 1.0/5.0");
    }
  }
  // 2. Moon + Yggdrasil revives a distant dead ally near the Moon anchor.
  {
    w::Loadout healer_loadout{};
    healer_loadout[0] = {w::Petal::moon, w::Rarity::ultra};
    healer_loadout[1] = {w::Petal::yggdrasil, w::Rarity::ultra};
    auto instance = world(healer_loadout);
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto ally_life = instance->players().find_account(core::AccountId(2))->life;
    const auto ally_body = instance->players().find_account(core::AccountId(2))->body;
    const auto healer_pos = instance->bodies().find(player(*instance).body)->position;
    instance->enqueue_kill(ally_life);
    instance->step(.05);
    check(instance->players().find_account(core::AccountId(2))->phase == sim::PlayerPhase::dead,
          "ally must be dead before distant Moon+Ygg revive");
    // Place dead ally at distance 240 (beyond normal flower attack reach, within Moon+Ygg reach).
    instance->bodies().find(ally_body)->position = healer_pos + core::Vec2{240, 0};
    instance->enqueue_input(core::ConnectionId(1), player(*instance).life,
                            {1, sim::input_attack_bit, 0.0, 0, 255, 1});
    // Yggdrasil takes 5.0s activation time after reaching the corpse.
    steps(*instance, 160);
    check(instance->players().find_account(core::AccountId(2))->phase == sim::PlayerPhase::alive,
          "Moon + Yggdrasil must revive a distant dead teammate");
  }
}

void silverfish_carried_garbage_respects_walls() {
  auto walled = w::GardenMap::load_from_text(R"({
    "schema":"world.compiled-map/1","mapId":"fixture","source":{"sha256":"test"},
    "grid":{"width":32,"height":32,"tileWidth":64},
    "bounds":{"minX":0,"minY":0,"maxX":2048,"maxY":2048},
    "playableRegion":{"minX":0,"minY":0,"maxX":2048,"maxY":2048},
    "spawn":[500,1000],
    "collision":[[[900,0],[1000,0],[1000,2048],[900,2048]]],
    "spawnAreas":[],"checkpoints":[],"warps":[],
    "respawnAreas":[{"x":400,"y":900,"width":200,"height":200,"center":[500,1000],
                    "shape":{"kind":"rectangle","points":[[400,900],[600,900],[600,1100],[400,1100]]}}]
  })");
  w::WorldInstance instance(core::WorldInstanceId(88), std::move(walled), 7, catalog());
  instance.enqueue_loadout(core::AccountId(1), {});
  instance.enqueue_join(core::AccountId(1), core::ConnectionId(1));
  instance.enqueue_fixture("empty");
  instance.step(.05);
  // Spawn a Silverfish (small) and a larger Garbage near the wall at x=900.
  const auto sf = instance.spawn_mob_from_catalog(w::Mob::silverfish, w::Rarity::common, {760, 1000});
  const auto gb = instance.spawn_mob_from_catalog(w::Mob::garbage, w::Rarity::rare, {810, 1000});
  instance.profile(sf)->damage = 0;
  instance.profile(gb)->damage = 0;
  // Place player on the other side of the wall so Silverfish tries to push toward x=900.
  instance.bodies().find(instance.players().find_account(core::AccountId(1))->body)->position =
      {1200, 1000};
  for (int i = 0; i < 60; ++i) {
    instance.step(.05);
    const auto* gb_body = instance.bodies().find(gb);
    const auto* gb_prof = instance.profile(gb);
    if (gb_body && gb_prof) {
      check(!instance.map().mob_blocked(gb_body->position, gb_prof->radius) &&
                gb_body->position.x < 900.0,
            "Silverfish-carried Garbage must never clip into or cross a solid wall");
    }
  }
}

void configurable_summon_size_and_corruption_pvp() {
  // 1. Summon size multiplier scales egg hatchlings & Pharaoh Crown Mummy Beetles.
  {
    w::Loadout eq{};
    eq[0] = {w::Petal::beetle_egg, w::Rarity::common};
    auto base_world = world(eq);
    auto base_tuning = base_world->gameplay_tuning();
    base_tuning.summon_size_multiplier = 1.0;
    base_world->set_gameplay_tuning(base_tuning);
    steps(*base_world, 8);
    const auto egg1 = base_world->petal_slot_status(player(*base_world).life)[0].petals[0];
    base_world->profile(egg1)->health = 0;
    base_world->step(.05);
    double radius_1x = 0;
    for (const auto& body : base_world->bodies().snapshot()) {
      const auto* p = base_world->profile(body.id);
      if (p && p->kind == w::EntityKind::mob && p->mob == w::Mob::beetle && p->owner.valid()) {
        radius_1x = p->radius;
      }
    }

    auto big_world = world(eq);
    auto big_tuning = big_world->gameplay_tuning();
    big_tuning.summon_size_multiplier = 2.5;
    big_world->set_gameplay_tuning(big_tuning);
    steps(*big_world, 8);
    const auto egg2 = big_world->petal_slot_status(player(*big_world).life)[0].petals[0];
    big_world->profile(egg2)->health = 0;
    big_world->step(.05);
    double radius_25x = 0;
    for (const auto& body : big_world->bodies().snapshot()) {
      const auto* p = big_world->profile(body.id);
      if (p && p->kind == w::EntityKind::mob && p->mob == w::Mob::beetle && p->owner.valid()) {
        radius_25x = p->radius;
      }
    }
    check(radius_1x > 0 && radius_25x > radius_1x * 2.0,
          "summon_size_multiplier must scale summoned mob radius");
  }

  // 2. Ultra/Super direct Corruption PvP toggle & min-level gate + Eternal aura radius.
  {
    w::Loadout corr_eq{};
    corr_eq[0] = {w::Petal::corruption, w::Rarity::ultra};
    corr_eq[1] = {w::Petal::basic, w::Rarity::common};
    auto instance = world(corr_eq);
    instance->enqueue_level(core::AccountId(1), 30);
    instance->enqueue_level(core::AccountId(2), 25);
    instance->enqueue_level(core::AccountId(3), 10);
    instance->enqueue_loadout(core::AccountId(2), {});
    instance->enqueue_loadout(core::AccountId(3), {});
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->enqueue_join(core::AccountId(3), core::ConnectionId(3));
    steps(*instance, 2);

    const auto p1 = instance->players().find_account(core::AccountId(1))->body;
    const auto p2 = instance->players().find_account(core::AccountId(2))->body;
    const auto p3 = instance->players().find_account(core::AccountId(3))->body;
    const auto center = instance->bodies().find(p1)->position;
    instance->bodies().find(p2)->position = center + core::Vec2{400, 0};
    instance->bodies().find(p3)->position = center + core::Vec2{800, 0};

    // Default: Ultra Corruption PvP is OFF.
    {
      w::InteractionRules rules(*instance);
      check(!rules.pvp_target(core::AccountId(1), *instance->profile(p2)) &&
                !rules.pvp_target(core::AccountId(2), *instance->profile(p1)) &&
                instance->locked_equipment_slots(core::AccountId(1)).empty(),
            "Ultra Corruption PvP must remain disabled by default");
    }

    // Turn ON Ultra Corruption PvP with min level 20.
    auto tuning = instance->gameplay_tuning();
    tuning.ultra_corruption_pvp_enabled = true;
    tuning.corruption_pvp_min_level = 20;
    instance->set_gameplay_tuning(tuning);
    steps(*instance, 1);
    {
      w::InteractionRules rules(*instance);
      check(rules.pvp_target(core::AccountId(1), *instance->profile(p2)) &&
                rules.pvp_target(core::AccountId(2), *instance->profile(p1)),
            "Enabled Ultra Corruption must allow bidirectional PvP against Lv>=20 players");
      check(!rules.pvp_target(core::AccountId(1), *instance->profile(p3)) &&
                !rules.pvp_target(core::AccountId(3), *instance->profile(p1)),
            "Enabled Ultra Corruption must respect corruption_pvp_min_level");
      check(!instance->locked_equipment_slots(core::AccountId(1)).empty(),
            "Enabled Ultra Corruption must lock its slot when unique_corruption_locks_slot is on");
    }

    // Eternal Corruption aura toggle & custom aura radius (600 units).
    w::Loadout et_eq{};
    et_eq[0] = {w::Petal::corruption, w::Rarity::eternal};
    auto et_world = world(et_eq);
    et_world->enqueue_loadout(core::AccountId(2), {});
    et_world->enqueue_loadout(core::AccountId(3), {});
    et_world->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    et_world->enqueue_join(core::AccountId(3), core::ConnectionId(3));
    steps(*et_world, 2);
    const auto e1 = et_world->players().find_account(core::AccountId(1))->body;
    const auto e2 = et_world->players().find_account(core::AccountId(2))->body;
    const auto e3 = et_world->players().find_account(core::AccountId(3))->body;
    const auto ec = et_world->bodies().find(e1)->position;
    et_world->bodies().find(e2)->position = ec + core::Vec2{450, 0};
    et_world->bodies().find(e3)->position = ec + core::Vec2{900, 0};
    auto et_tuning = et_world->gameplay_tuning();
    et_tuning.eternal_corruption_pvp_enabled = true;
    et_tuning.corruption_aura_radius = 600.0;
    et_world->set_gameplay_tuning(et_tuning);
    steps(*et_world, 2);
    check(et_world->profile(e2)->status.corrupted_until > et_world->elapsed() &&
              et_world->profile(e3)->status.corrupted_until <= et_world->elapsed(),
          "Enabled Eternal Corruption must apply corruption aura within configurable aura radius");
  }
}

void recent_gameplay_fixes_coverage() {
  // 1. Dead Leaf applies petal_health_bonus on spawn and rescales live petals dynamically.
  {
    w::Loadout base{};
    base[0] = {w::Petal::rock, w::Rarity::epic};
    auto instance = world(base);
    const auto rock_before = instance->petal_slot_status(player(*instance).life)[0].petals[0];
    check(rock_before.valid() && instance->profile(rock_before) != nullptr,
          "Initial Rock petal must exist before Dead Leaf check");
    const double base_max = instance->profile(rock_before)->max_health;
    w::Loadout with_dead_leaf = base;
    with_dead_leaf[1] = {w::Petal::dead_leaf, w::Rarity::super};
    instance->enqueue_loadout(core::AccountId(1), with_dead_leaf);
    // Allow swap reload (2.5s) to finish so Dead Leaf becomes active.
    steps(*instance, 60);
    const double bonus = instance->player_stats(player(*instance).life).petal_health_bonus;
    check(bonus > 0.4, "Super Dead Leaf must contribute petal_health_bonus to player stats");
    check(instance->profile(rock_before) != nullptr,
          "Live Rock petal must survive equipping Dead Leaf");
    const double boosted_max = instance->profile(rock_before)->max_health;
    check(std::abs(boosted_max - base_max * (1.0 + bonus)) < 1e-4,
          "Equipping Dead Leaf must rescale already-live petals' max health");
    instance->enqueue_loadout(core::AccountId(1), base);
    steps(*instance, 2);
    check(instance->profile(rock_before) != nullptr &&
              std::abs(instance->profile(rock_before)->max_health - base_max) < 1e-4,
          "Unequipping Dead Leaf must restore live petals' base max health");
  }

  // 2. Bubble bounces off walls with configurable restitution (default 0.5) and Eternal Bubble pops faster than Super at 55ms tick.
  {
    const auto run_bubble_wall_bounce = [&](double restitution) {
      auto wall_map = w::GardenMap::load_from_text(R"({
        "schema":"world.compiled-map/1","mapId":"bubble_wall","source":{"sha256":"test"},
        "grid":{"width":64,"height":64,"tileWidth":64},
        "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "spawn":[3980,2048],"collision":[],"spawnAreas":[],"checkpoints":[],"warps":[],"respawnAreas":[]
      })");
      w::WorldInstance wall_world(core::WorldInstanceId(94), std::move(wall_map), 7, catalog());
      auto tuning = wall_world.gameplay_tuning();
      tuning.bubble_wall_bounce = restitution;
      wall_world.set_gameplay_tuning(tuning);
      w::Loadout loadout{};
      loadout[0] = {w::Petal::bubble, w::Rarity::super};
      wall_world.enqueue_loadout(core::AccountId(1), loadout);
      wall_world.enqueue_join(core::AccountId(1), core::ConnectionId(1));
      wall_world.enqueue_fixture("empty");
      wall_world.step(.05);
      const auto* wall_player = wall_world.players().find_account(core::AccountId(1));
      check(wall_player != nullptr, "Bubble wall fixture player must join");
      const auto flower = wall_player->body;
      // Place bubble on the left of the flower so defending propels the flower right into x=4096 wall.
      const auto slot_petal = wall_world.petal_slot_status(wall_player->life)[0].petals[0];
      check(slot_petal.valid() && wall_world.bodies().find(slot_petal) != nullptr &&
                wall_world.profile(slot_petal) != nullptr,
            "Bubble petal must materialize before wall bounce check");
      wall_world.bodies().find(slot_petal)->position = {3915, 2048};
      wall_world.profile(slot_petal)->previous_position = {3915, 2048};
      wall_world.profile(flower)->previous_position = {3980, 2048};
      std::uint32_t seq = 1;
      double min_vx = 0.0;
      for (int i = 0; i < 12; ++i) {
        const auto buttons = static_cast<std::uint8_t>(
            sim::input_baseline_bit | (i == 0 ? sim::input_defend_bit : 0));
        wall_world.enqueue_input(core::ConnectionId(1), wall_player->life,
                                 {seq++, buttons, 0, 0, 255, 1});
        wall_world.step(.05);
        min_vx = std::min(min_vx, wall_world.profile(flower)->knockback.x);
      }
      return min_vx;
    };
    const double default_vx = run_bubble_wall_bounce(0.5);
    const double full_vx = run_bubble_wall_bounce(1.0);
    const double disabled_vx = run_bubble_wall_bounce(0.0);
    check(default_vx < -100.0, "Default 0.5 Bubble wall bounce must still reflect velocity");
    check(full_vx < default_vx * 1.6 && default_vx > full_vx * 0.65,
          "Default 0.5 Bubble wall bounce must be roughly half of 1.0 elastic bounce");
    check(disabled_vx >= -1e-6,
          "Setting bubble_wall_bounce=0 must disable wall reflection");

    // Verify oblique resolve_bounce preserves tangential speed and scales normal speed by restitution.
    auto oblique_map = w::GardenMap::load_from_text(R"({
      "schema":"world.compiled-map/1","mapId":"oblique_bounce","source":{"sha256":"test"},
      "grid":{"width":64,"height":64,"tileWidth":64},
      "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
      "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
      "spawn":[2048,2048],"collision":[],"spawnAreas":[],"checkpoints":[],"warps":[],"respawnAreas":[]
    })");
    const auto oblique = oblique_map.resolve_bounce({4050, 2000}, {100, 100}, 25, false, 0.5);
    const auto reflected_vec = oblique.direction * (std::hypot(100.0, 100.0) * oblique.speed_scale);
    check(oblique.bounced && std::abs(reflected_vec.x - (-50.0)) < 1e-3 &&
              std::abs(reflected_vec.y - 100.0) < 1e-3,
          "Oblique wall bounce must scale normal velocity by restitution and preserve tangent");

    const auto count_pops = [](w::Rarity rarity) {
      w::Loadout eq{};
      eq[0] = {w::Petal::bubble, rarity};
      w::TalentSet talents{32, 33, 34, 35, 36, 37, 38, 72};  // reload1..reload8
      auto inst = world(eq, talents);
      std::uint32_t s = 1;
      int pops = 0;
      for (int i = 0; i < 180; ++i) {
        inst->enqueue_input(
            core::ConnectionId(1), player(*inst).life,
            {s++, static_cast<std::uint8_t>(sim::input_baseline_bit | sim::input_defend_bit),
             0, 0, 255, 1});
        const auto cur = inst->events().size();
        inst->step(.055);
        for (std::size_t e = cur; e < inst->events().size(); ++e) {
          if (std::holds_alternative<w::event::PetalPropel>(inst->events()[e].payload)) ++pops;
        }
      }
      return pops;
    };
    const int super_pops = count_pops(w::Rarity::super);
    const int eternal_pops = count_pops(w::Rarity::eternal);
    check(eternal_pops > super_pops + 20,
          "Eternal Bubble must propel significantly faster than Super Bubble at 55ms ticks");
  }

  // 3. Queen Fire Ant eggs hatch into Fire Ant Soldiers without super broadcasts or egg drops;
  //    naturally spawned Fire Ant Eggs still drop normally.
  {
    auto instance = world();
    instance->bodies().find(player(*instance).body)->position = {3000, 3000};
    const auto queen = instance->spawn_mob_from_catalog(
        w::Mob::fire_ant_queen, w::Rarity::super, {3200, 3000});
    check(queen.valid() && instance->profile(queen) != nullptr,
          "Super Queen Fire Ant must spawn cleanly");
    instance->profile(queen)->damage = 0;
    (void)instance->take_chat_events();
    core::EntityId laid_egg;
    core::EntityId hatched_soldier;
    for (int i = 0; i < 120; ++i) {
      instance->step(.05);
      for (const auto& entry : instance->visible_entities()) {
        if (entry.kind != w::EntityKind::mob) continue;
        if (entry.mob == w::Mob::fire_ant_egg && !laid_egg.valid()) laid_egg = entry.id;
        if (entry.mob == w::Mob::fire_ant_soldier && !hatched_soldier.valid()) {
          hatched_soldier = entry.id;
        }
      }
      if (hatched_soldier.valid()) break;
    }
    check(laid_egg.valid() && hatched_soldier.valid(),
          "Queen Fire Ant must lay Fire Ant Eggs that hatch into Fire Ant Soldiers");
    bool saw_egg_or_soldier_broadcast = false;
    for (const auto& chat : instance->take_chat_events()) {
      if (const auto* spawn = std::get_if<w::MobSpawnAnnouncement>(&chat)) {
        if (spawn->mob.mob == w::Mob::fire_ant_egg ||
            spawn->mob.mob == w::Mob::fire_ant_soldier) {
          saw_egg_or_soldier_broadcast = true;
        }
      }
    }
    check(!saw_egg_or_soldier_broadcast,
          "Queen-laid eggs and hatched soldiers must not trigger global Super spawn broadcasts");
    // Natural Fire Ant Egg (no queen summoner) retains catalog drop table entries.
    const auto& fire_egg_def = catalog()->mob(w::Mob::fire_ant_egg);
    check(std::ranges::any_of(fire_egg_def.drops, [](const auto& drop) {
            return drop.petal == w::Petal::ant_egg || drop.petal == w::Petal::beetle_egg ||
                   drop.petal == w::Petal::yucca;
          }) || !fire_egg_def.drops.empty(),
          "Natural Fire Ant Egg must retain its catalog drops");
  }

  // 4. Poison balance: Privet owner-scoped burst, Uranium non-stacking + no Concentrated 1.2x,
  //    Iris -50% vs flower, and Dandelion PvP 0.5x + per-source dedup + multiplicative stacking.
  {
    auto instance = world();
    instance->enqueue_loadout(core::AccountId(2), {});
    instance->enqueue_join(core::AccountId(2), core::ConnectionId(2));
    instance->step(.05);
    const auto* p2 = instance->players().find_account(core::AccountId(2));
    check(p2 != nullptr, "Second player joins for Privet owner-scoping test");
    const auto target = instance->spawn_mob(w::Mob::rock, {3160, 3000}, 40, 10000);
    instance->profile(target)->damage = 0;
    instance->profile(target)->status.poison_effects.push_back(
        {500.0, instance->elapsed() + 10.0, core::EntityId{}, p2->life, core::AccountId(2), w::Mob::none});
    instance->profile(target)->status.poison_effects.push_back(
        {100.0, instance->elapsed() + 10.0, core::EntityId{}, player(*instance).life,
         core::AccountId(1), w::Mob::none});
    instance->profile(target)->status.refresh_poison(instance->elapsed());
    (void)petal(*instance, w::Petal::privet, {3160, 3000});
    const auto cur = instance->events().size();
    instance->step(.001);
    double burst = 0.0;
    for (std::size_t e = cur; e < instance->events().size(); ++e) {
      if (const auto* hc = instance->events()[e].get<w::event::HealthChange>();
          hc && instance->events()[e].entity == target && hc->hit.cause == w::DamageCause::privet) {
        burst -= hc->delta;
      }
    }
    check(std::abs(burst - 20.0) < 1e-4,
          "Privet must burst only its owner's poison DPS (100*0.2=20), not another player's 500 DPS");

    // Uranium radiation must not stack with owner's own poison debuff and must ignore Concentrated 1.2x.
    w::Loadout ur_eq{};
    ur_eq[0] = {w::Petal::uranium, w::Rarity::common};
    w::TalentSet conc{83};  // concentrated_poison
    auto ur_plain = world(ur_eq);
    auto ur_conc = world(ur_eq, conc);
    // Let Uranium finish its activation delay and keep flower alive during warmup.
    ur_plain->profile(player(*ur_plain).body)->status.invulnerable_until = 100;
    ur_conc->profile(player(*ur_conc).body)->status.invulnerable_until = 100;
    steps(*ur_plain, 40);
    steps(*ur_conc, 40);
    const auto mob_plain = ur_plain->spawn_mob(w::Mob::rock, {3200, 3000}, 20, 10000);
    const auto mob_conc = ur_conc->spawn_mob(w::Mob::rock, {3200, 3000}, 20, 10000);
    ur_plain->profile(mob_plain)->damage = 0;
    ur_conc->profile(mob_conc)->damage = 0;
    ur_plain->step(.05);
    ur_conc->step(.05);
    const double dmg_plain = 10000.0 - ur_plain->profile(mob_plain)->health;
    const double dmg_conc = 10000.0 - ur_conc->profile(mob_conc)->health;
    check(dmg_plain > 0.0 && std::abs(dmg_plain - dmg_conc) < 1e-6,
          "Uranium radiation must not gain Concentrated Poison's 1.2x DPS multiplier");
    // Now add stronger own poison debuff -> radiation adds zero extra damage.
    const auto before_hp = ur_plain->profile(mob_plain)->health;
    ur_plain->profile(mob_plain)->status.poison_effects.push_back(
        {5000.0, ur_plain->elapsed() + 10.0, core::EntityId{}, player(*ur_plain).life,
         core::AccountId(1), w::Mob::none});
    ur_plain->profile(mob_plain)->status.refresh_poison(ur_plain->elapsed());
    const auto rad_cur = ur_plain->events().size();
    ur_plain->step(.05);
    bool saw_rad = false;
    for (std::size_t e = rad_cur; e < ur_plain->events().size(); ++e) {
      if (const auto* hc = ur_plain->events()[e].get<w::event::HealthChange>();
          hc && ur_plain->events()[e].entity == mob_plain &&
          hc->hit.cause == w::DamageCause::radiation) {
        saw_rad = true;
      }
    }
    check(!saw_rad && ur_plain->profile(mob_plain)->health < before_hp,
          "Uranium radiation must not stack on top of a stronger own poison debuff");

    // Dandelion anti-heal: multiplicative stacking on players, additive on mobs.
    w::StatusEffects player_status;
    player_status.healing_debuffs.push_back({0.2, 10.0, core::EntityId{core::WorldInstanceId(1), 1, 1}});
    player_status.healing_debuffs.push_back({0.2, 10.0, core::EntityId{core::WorldInstanceId(1), 2, 1}});
    player_status.healing_debuffs.push_back({0.2, 10.0, core::EntityId{core::WorldInstanceId(1), 3, 1}});
    player_status.refresh_healing_debuffs(1.0, true);
    check(std::abs(player_status.heal_reduction - (1.0 - 0.8 * 0.8 * 0.8)) < 1e-9,
          "Player Dandelion anti-heal must stack multiplicatively instead of locking at 100%");
    w::StatusEffects mob_status;
    mob_status.healing_debuffs.push_back({0.4, 10.0, core::EntityId{core::WorldInstanceId(1), 1, 1}});
    mob_status.healing_debuffs.push_back({0.4, 10.0, core::EntityId{core::WorldInstanceId(1), 2, 1}});
    mob_status.refresh_healing_debuffs(1.0, false);
    check(std::abs(mob_status.heal_reduction - 0.8) < 1e-9,
          "Mob Dandelion anti-heal must remain additive");
  }
  // Verify catalog base radii match native client.wasm slot12 values.
  check(std::abs(catalog()->mob(w::Mob::ant_soldier_diver).simulation_radius - 20.0) < 1e-6 &&
            std::abs(catalog()->mob(w::Mob::ladybug_shiny).simulation_radius - 33.5) < 1e-6 &&
            std::abs(catalog()->mob(w::Mob::ghost).simulation_radius - 25.0) < 1e-6 &&
            std::abs(catalog()->mob(w::Mob::trader).simulation_radius - 25.0) < 1e-6,
        "Diver Ant, Shiny Ladybug, Ghost, and Trader must carry native base radii");

  // Ghost spawns a rarity-scaled ring of orbiting Basic petals, holds defensive
  // orbit while neutral, extends into attacking orbit when provoked, respects
  // Paranormal Goggles for petal combat, and cleans up petals on death.
  {
    w::Loadout goggles_loadout{};
    goggles_loadout[0] = {w::Petal::goggles, w::Rarity::mythic};
    auto instance = world(goggles_loadout);
    steps(*instance, 2);
    const auto flower = player(*instance).body;
    instance->profile(flower)->status.invulnerable_until = 0;
    const auto origin = instance->bodies().find(flower)->position;

    for (const auto [rarity, expected_count] :
         {std::pair{w::Rarity::common, std::size_t{5}},
          std::pair{w::Rarity::rare, std::size_t{7}},
          std::pair{w::Rarity::mythic, std::size_t{10}}}) {
      const auto g = instance->spawn_mob_from_catalog(w::Mob::ghost, rarity,
                                                      origin + core::Vec2{900, 0});
      steps(*instance, 2);
      const auto view = instance->view(g);
      check(view && view->npc_equipment && view->defend && !view->attack,
            "Unprovoked Ghost must expose npc_equipment in defensive stance");
      std::size_t basics = 0;
      double mean_dist = 0;
      const auto gpos = instance->bodies().find(g)->position;
      for (const auto& entity : instance->visible_entities()) {
        if (entity.kind == w::EntityKind::petal && entity.projectile_source == g &&
            entity.petal == w::Petal::basic && entity.rarity == rarity) {
          ++basics;
          mean_dist += (entity.position - gpos).length();
        }
      }
      check(basics == expected_count,
            "Ghost must spawn the rarity-scaled count of orbiting Basic petals");
      const double defend_dist = mean_dist / static_cast<double>(basics);

      // Provoking Ghost via damage switches it to attacking stance and extends Basics outward.
      projectile_hit(*instance, g, instance->profile(g)->armor + 5.0);
      steps(*instance, 20);
      const auto aggro_view = instance->view(g);
      check(aggro_view && aggro_view->attack && !aggro_view->defend,
            "Provoked Ghost must transition to attacking stance");
      double aggro_dist = 0;
      std::size_t aggro_basics = 0;
      const auto gpos2 = instance->bodies().find(g)->position;
      for (const auto& entity : instance->visible_entities()) {
        if (entity.kind == w::EntityKind::petal && entity.projectile_source == g &&
            entity.petal == w::Petal::basic) {
          ++aggro_basics;
          aggro_dist += (entity.position - gpos2).length();
        }
      }
      check(aggro_basics == expected_count &&
                (aggro_dist / static_cast<double>(aggro_basics)) > defend_dist + 25.0,
            "Provoked Ghost must extend its orbiting Basic petals outward");

      // Erasing/killing Ghost cleans up all its Basic petals.
      instance->erase_entity(g);
      std::size_t leftover = 0;
      for (const auto& entity : instance->visible_entities()) {
        if (entity.kind == w::EntityKind::petal && entity.projectile_source == g) ++leftover;
      }
      check(leftover == 0, "Removing Ghost must clean up all orbiting Basic petals");
    }

    // Without matching Goggles, Ghost's Basic petals cannot damage or be damaged by the player.
    auto blind_world = world(w::Loadout{{w::Petal::basic, w::Rarity::ultra}});
    steps(*blind_world, 60);
    const auto blind_flower = player(*blind_world).body;
    blind_world->profile(blind_flower)->status.invulnerable_until = 0;
    const auto blind_hp_before = blind_world->profile(blind_flower)->health;
    const auto blind_pos = blind_world->bodies().find(blind_flower)->position;
    const auto rare_ghost = blind_world->spawn_mob_from_catalog(
        w::Mob::ghost, w::Rarity::rare, blind_pos + core::Vec2{40, 0});
    steps(*blind_world, 15);
    check(blind_world->profile(blind_flower)->health == blind_hp_before,
          "Ghost's orbiting Basic petals must not damage a player lacking matching Goggles");
    blind_world->erase_entity(rare_ghost);
  }
}

int main() {
  florr::world::WorldInstance::enable_event_diagnostics();
  try {
    bean_fixed_damage_and_allied_bonus();
    tomato_damage_grows_after_activation();
    starfish_facing_with_lentil();
    starfish_and_yucca_attract_to_dummy();
    attraction_eligibility();
    non_extending_attack_petals_stay_neutral();
    extending_support_petals_follow_stance();
    dandelion_copies_follow_the_orbit();
    dust_fans_out_when_attacking();
    honey_attracts_mobs_across_range_and_pursuits();
    duplicator_split_petals_apply_effects();
    wild_sandstorm_wanders_randomly_and_super_pulls();
    super_bush_summons_diverse_ultra_jungle_mobs();
    carrot_radial_launch_range_and_bounces();
    grapes_and_peas_cluster_defend_and_poison();
    status_corrupted_players_pvp_without_corruption_petal();
    relic_aura_appearance_and_unique_corruption_pvp();
    poo_changes_acquisition_only();
    moon_orbit_and_bubble_recipient();
    moon_anchor_petal_reload_and_radial_direction();
    moon_and_shortcut_collision_boxes();
    second_chance_resets_after_continuing();
    privet_bursts_existing_poison_once();
    chip_evades_damage_except_lightning();
    card_keeps_type_and_uses_suit_stats();
    nazar_absorbs_physical_lightning_and_poison_per_tick();
    lightning_chain_measures_body_edges();
    egg_hatch_probability_position_and_target();
    crown_summon_and_mummy_totem_exclusion();
    defeated_summons_transfer_aggro_to_their_living_owner();
    invulnerability_prevents_aggro();
    summon_and_mecha_missile_prioritize_player_nearest();
    players_do_not_collide_near_portals();
    missile_auto_aim_leads_moving_targets_and_pvp();
    compass_ignores_super_and_eternal_target_dummies();
    jungle_spawns_eternal_target_dummy_above_super();
    egg_break_near_wall_and_random_mob_facing();
    moth_attracted_by_bulb_approaches_even_when_damaged();
    ghost_requires_matching_goggles_for_combat_and_collision();
    corrupted_moon_pvp_and_plank_bonus();
    corrupted_digger_becomes_red_hostile_and_damageable();
    corruption_cancels_bandage_locks_unique_and_converts_beetles();
    bandage_dead_clears_skin_and_effect_after_unrevivable();
    square_and_crown_summon_caps_prevent_infinite_summon();
    physics_orbit_moon_mass_and_moon_ygg_distant_revive();
    silverfish_carried_garbage_respects_walls();
    configurable_summon_size_and_corruption_pvp();
    recent_gameplay_fixes_coverage();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  std::cout << "Gameplay fixes passed\n";
}

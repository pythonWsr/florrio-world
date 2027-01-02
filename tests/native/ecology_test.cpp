#include "world/world_instance.hpp"
#include "world/natural_spawn_rarity.hpp"

#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace core = florr::core;
namespace w = florr::world;

namespace {
void check(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

w::GardenMap fixture(std::string_view biome, std::string_view mobs, int difficulty = 0, int delay = 0) {
  std::ostringstream text;
  text << R"({"schema":"world.compiled-map/1","mapId":")" << biome << R"(",
    "source":{"sha256":"fixture"},"grid":{"width":16,"height":16,"tileWidth":512},
    "bounds":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
    "playableRegion":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
    "spawn":[500,500],"collision":[],"checkpoints":[],"warps":[],"respawnAreas":[],
    "spawnAreas":[{"id":"pool","points":[[1000,1000],[6000,1000],[6000,6000],[1000,6000]],
      "shape":{"kind":"rectangle","points":[[1000,1000],[6000,1000],[6000,6000],[1000,6000]]},
      "mobs":")"
       << mobs << R"(","density":1.4,"difficulty":)" << difficulty
       << (difficulty == 0 ? R"(,"forceRarity":0)" : "") << R"(,
      "team":0,"extraSpawnDelay":)" << delay << R"(}]
  })";
  return w::GardenMap::load_from_text(text.str());
}

void configurable_population(const std::shared_ptr<const w::WorldCatalog>& catalog) {
  w::WorldInstance world(core::WorldInstanceId(1), fixture("garden", "rock"), 1, catalog);
  world.step(.05);
  const auto initial = world.spawn_area_status().front();
  check(initial.capacity == 32 && initial.population == 32, "Garden retains its initial target");
  const auto first = world.visible_entities().front().id;
  world.set_spawn_area_settings(7'000'000, {{"garden", 3'500'000}});
  auto zone = world.spawn_area_status().front();
  check(zone.capacity == 10 && zone.population == 32 && world.profile(first) &&
            zone.next_attempt == initial.next_attempt && zone.successful_spawns == initial.successful_spawns,
        "changing targets preserves existing mobs, population, timers and statistics");
  world.step(.05);
  check(world.spawn_area_status().front().successful_spawns == 32,
        "an over-capacity area stops replenishing without deleting live mobs");
  world.set_spawn_area_settings(7'000'000, {});
  check(world.spawn_area_status().front().capacity == 5, "clearing a map override uses the default");
  world.set_spawn_area_settings(500'000, {});
  world.step(.05);
  zone = world.spawn_area_status().front();
  check(zone.capacity == 70 && zone.population == 70 && world.profile(first),
        "increasing the target replenishes the same live area");
  world.erase_entity(first);
  check(std::abs(world.spawn_area_status().front().next_attempt - world.elapsed()) < 1e-9,
        "zero-delay areas have no extra respawn wait");
  world.step(.05);
  check(world.spawn_area_status().front().population == 70, "zero-delay areas refill on the next tick");

  w::WorldInstance delayed(core::WorldInstanceId(2), fixture("fixture", "rock", 0, 2), 1, catalog);
  delayed.step(1);
  check(delayed.spawn_area_status().front().population == 0, "initial spawn retains the map delay");
  delayed.step(1);
  const auto target = delayed.visible_entities().front().id;
  delayed.erase_entity(target);
  check(delayed.spawn_area_status().front().next_attempt == 4, "removal waits only the map's two seconds");
  delayed.step(1);
  check(delayed.spawn_area_status().front().population == 34, "map delay is respected before expiry");
  delayed.step(1);
  check(delayed.spawn_area_status().front().population == 35, "map delay refills at exact expiry");

  w::WorldInstance pyramid(core::WorldInstanceId(3), w::GardenMap::generate_pyramid(1), 1, catalog);
  pyramid.set_spawn_area_settings(1, {});
  for (std::size_t i = 0; i < pyramid.map().spawn_areas().size(); ++i) {
    if (pyramid.map().spawn_areas()[i].capacity_override) {
      check(pyramid.spawn_area_status()[i].capacity == 1, "fixed Pharaoh encounters retain one slot");
    }
  }
}

void failed_spawn_retries(const std::shared_ptr<const w::WorldCatalog>& catalog) {
  for (const int delay : {0, 2}) {
    std::ostringstream text;
    text << R"({"schema":"world.compiled-map/1","mapId":"fixture",
      "source":{"sha256":"fixture"},"grid":{"width":8,"height":8,"tileWidth":64},
      "bounds":{"minX":0,"minY":0,"maxX":512,"maxY":512},
      "playableRegion":{"minX":0,"minY":0,"maxX":512,"maxY":512},
      "spawn":[55,55],"collision":[],"checkpoints":[],"warps":[],"respawnAreas":[],
      "spawnAreas":[{"id":"small-pool","points":[[255,255],[256,255],[256,256],[255,256]],
        "shape":{"kind":"rectangle","points":[[255,255],[256,255],[256,256],[255,256]]},
        "mobs":"rock","density":2,"difficulty":0,"forceRarity":0,
        "team":0,"extraSpawnDelay":)" << delay << R"(}]})";
    w::WorldInstance world(core::WorldInstanceId(1), w::GardenMap::load_from_text(text.str()),
                           1, catalog);
    world.set_spawn_area_settings(1, {});
    world.step(1);
    if (delay) world.step(1);
    const auto initial = world.spawn_area_status().front();
    check(initial.capacity == 2 && initial.population == 1 && initial.blocked_attempts == 1,
          "a crowded area can only partially fill its target");
    check(initial.next_attempt == world.elapsed() + 4,
          "a partial refill backs off after exhausting placement attempts");
    for (int tick = 0; tick < 60; ++tick) world.step(.05);
    check(world.spawn_area_status().front().attempted_positions == initial.attempted_positions,
          "crowded areas do not repeat placement work on intervening ticks");
    world.step(1);
    world.step(.05);
    const auto retried = world.spawn_area_status().front();
    check(retried.blocked_attempts == 2 &&
              retried.attempted_positions == initial.attempted_positions + 32,
          "crowded areas resume bounded placement attempts after the retry delay");

    const auto victim = world.visible_entities().front().id;
    world.erase_entity(victim);
    check(world.spawn_area_status().front().next_attempt == world.elapsed() + delay,
          "a freed position cancels failure backoff and keeps only the map delay");
    if (delay) {
      world.step(1);
      check(world.spawn_area_status().front().population == 0,
            "cancelling failure backoff still respects the map delay");
      world.step(1);
    } else {
      world.step(.03);
    }
    const auto refilled = world.spawn_area_status().front();
    check(refilled.population == 1 && refilled.successful_spawns == 2 && !world.profile(victim),
          "freed positions refill without inheriting the failed-placement wait");
  }
}

void player_spawn_exclusion(const std::shared_ptr<const w::WorldCatalog>& catalog) {
  auto map = w::GardenMap::load_from_text(R"({
    "schema":"world.compiled-map/1","mapId":"fixture","source":{"sha256":"fixture"},
    "grid":{"width":16,"height":16,"tileWidth":512},
    "bounds":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
    "playableRegion":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
    "spawn":[1500,1500],"collision":[],"checkpoints":[],"warps":[],"respawnAreas":[],
    "spawnAreas":[{"id":"near-player","points":[[1400,1400],[1600,1400],[1600,1600],[1400,1600]],
      "shape":{"kind":"rectangle","points":[[1400,1400],[1600,1400],[1600,1600],[1400,1600]]},
      "mobs":"rock","density":1,"difficulty":0,"forceRarity":0,"team":0,"extraSpawnDelay":0}]
  })");
  w::WorldInstance world(core::WorldInstanceId(6), std::move(map), 5, catalog);
  world.enqueue_join(core::AccountId(1), core::ConnectionId(1));
  world.step(.05);
  auto zone = world.spawn_area_status().front();
  check(zone.capacity > 0 && zone.population == 0 && zone.blocked_attempts == 1,
        "natural spawns inside a live player's 500-unit clearance zone are rejected");

  const auto player_body = world.players().find_account(core::AccountId(1))->body;
  world.bodies().find(player_body)->position = {4000, 4000};
  for (int tick = 0; tick < 82; ++tick) world.step(.05);
  zone = world.spawn_area_status().front();
  check(zone.population > 0,
        "natural spawning resumes after the player moves outside the exclusion zone");
  const auto player_position = world.bodies().find(player_body)->position;
  for (const auto& entity : world.visible_entities()) {
    if (entity.kind == w::EntityKind::mob) {
      check((world.bodies().find(entity.id)->position - player_position).length() >= 500.0,
            "naturally spawned mobs are at least 500 units from each living player");
    }
  }

  const auto life = world.players().find_account(core::AccountId(1))->life;
  world.enqueue_kill(life);
  world.step(.05);
  world.bodies().find(player_body)->position = {1500, 1500};
  std::vector<core::EntityId> mobs;
  for (const auto& entity : world.visible_entities()) {
    if (entity.kind == w::EntityKind::mob) mobs.push_back(entity.id);
  }
  for (const auto id : mobs) world.erase_entity(id);
  world.step(.05);
  check(world.spawn_area_status().front().population > 0,
        "a retained dead player inside the exclusion zone does not block natural spawns");
}

void balanced_supers(const std::shared_ptr<const w::WorldCatalog>& catalog) {
  for (const int peak : {60, 75}) {
    const auto map = std::make_shared<const w::GardenMap>(fixture("fixture", "fly", peak));
    std::size_t heads{}, ultras{}, supers{};
    for (std::uint64_t seed = 1; seed <= 128; ++seed) {
      w::WorldInstance world(core::WorldInstanceId(1), map, seed, catalog);
      world.set_super_spawn_cooldowns(0, {});
      world.step(.05);
      const auto zone = world.spawn_area_status().front();
      check(zone.capacity == 35 && zone.population == 35, "Super balancing changed density");
      heads += zone.population;
      for (const auto& entity : world.visible_entities()) {
        if (entity.rarity == w::Rarity::ultra) ++ultras;
        if (entity.rarity == w::Rarity::super) ++supers;
      }
    }
    const double super_rate = static_cast<double>(supers) / heads;
    check(super_rate > .008 && super_rate < .022, "small maps must bound Super frequency");
    // Original Gaussian weights among Common through Ultra at difficulty 60 and 75.
    const double ultra_rate = static_cast<double>(ultras) / (heads - supers);
    check(std::abs(ultra_rate - (peak == 60 ? .05467 : .73057)) < .025,
          "Super balancing must preserve the original lower-tier distribution");
  }
  // Extrapolation above difficulty 75 (e.g. admin difficulty_offset or Clover luck)
  // reduces Mythic share toward Ultra while keeping Super frequency bounded.
  {
    const auto map = std::make_shared<const w::GardenMap>(fixture("fixture", "fly", 75));
    std::size_t heads{}, ultras{}, mythics{}, supers{};
    for (std::uint64_t seed = 1; seed <= 64; ++seed) {
      w::WorldInstance world(core::WorldInstanceId(1), map, seed, catalog);
      world.set_super_spawn_cooldowns(0, {});
      auto tuning = world.gameplay_tuning();
      tuning.spawn_zone_overrides[world.spawn_area_status().front().id].difficulty_offset = 10.0;
      world.set_gameplay_tuning(tuning);
      world.step(.05);
      heads += world.spawn_area_status().front().population;
      for (const auto& entity : world.visible_entities()) {
        if (entity.rarity == w::Rarity::mythic) ++mythics;
        if (entity.rarity == w::Rarity::ultra) ++ultras;
        if (entity.rarity == w::Rarity::super) ++supers;
      }
    }
    const double super_rate = static_cast<double>(supers) / heads;
    const double ultra_rate = static_cast<double>(ultras) / (heads - supers);
    const double mythic_rate = static_cast<double>(mythics) / (heads - supers);
    check(super_rate > .005 && super_rate < .025,
          "difficulty > 75 extrapolation must keep Super frequency bounded");
    check(ultra_rate > .93 && mythic_rate < .07,
          "difficulty > 75 extrapolation must raise Ultra share and reduce Mythic share");
  }
}

double weight(const w::MapSpawnArea& area, w::Mob kind) {
  double result{};
  for (const auto& choice : area.mobs) {
    if (choice.kind == kind) {
      result += choice.weight;
    }
  }
  return result;
}

void pool_contract() {
  const auto garden = fixture("garden", "garden:2;spider:3;hornet:4;rock:0");
  const auto& area = garden.spawn_areas().front();
  double total{};
  for (const auto& choice : area.mobs) {
    total += choice.weight;
  }
  check(std::abs(total - 9) < 1e-12, "pool expansion preserves the explicit TMJ pool weight");
  check(std::abs(weight(area, w::Mob::spider) - (3 + 2.0 * 30 / 328)) < 1e-12 &&
            std::abs(weight(area, w::Mob::hornet) - (4 + 2.0 * 43 / 328)) < 1e-12,
        "regional Spider/Hornet additions combine with their ordinary pool entries");

  const auto jungle = fixture("jungle", "jungle");
  const auto& forest = jungle.spawn_areas().front();
  constexpr double jungle_total = 990.6;
  check(std::abs(weight(forest, w::Mob::termite_mound) - 9.1 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::bush) - 125 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::leafbug) - 165 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::mantis) - 226 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::firefly) - 91 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::firefly_magic) - 1.5 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::wasp) - 220 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::centipede_evil) - 23 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::ladybug_dark) - 127 / jungle_total) < 1e-12 &&
            std::abs(weight(forest, w::Mob::leafbug_shiny) - 3 / jungle_total) < 1e-12,
        "Only the ordinary Jungle mound weight decreases by 30 percent");
  const auto regional = fixture("jungle", "jungle;termite_mound:0.1");
  check(std::abs(weight(regional.spawn_areas().front(), w::Mob::termite_mound) -
                 (9.1 / jungle_total + .1)) < 1e-12, "Regional mound additions remain independent");
  check(weight(forest, w::Mob::centipede) == 0 && weight(forest, w::Mob::centipede_evil) > 0 &&
            weight(forest, w::Mob::ladybug_dark) > 0,
        "Jungle resolves the native evil Centipede and dark Ladybug identities");
  check(weight(forest, w::Mob::termite_baby) == 0 && weight(forest, w::Mob::termite_worker) == 0 &&
            weight(forest, w::Mob::termite_soldier) == 0,
        "termites stay in explicit outdoor zones and mounds instead of the ordinary pool");
  const auto desert = fixture("desert", "desert");
  const auto& dunes = desert.spawn_areas().front();
  constexpr double desert_total = 1270;
  check(std::abs(weight(dunes, w::Mob::scorpion) - 483 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::beetle) - 457 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::sandstorm) - 153 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::cactus) - 61 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::centipede_desert) - 42 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::fire_ant_burrow) - 40 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::fire_ant_soldier) - 31 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::ladybug_shiny) - 2 / desert_total) < 1e-12 &&
            std::abs(weight(dunes, w::Mob::beetle_nazar) - 1 / desert_total) < 1e-12,
        "Desert's ordinary pool follows the recording-calibrated encounter weights");
  check(weight(dunes, w::Mob::fire_ant_baby) == 0 &&
            weight(dunes, w::Mob::fire_ant_worker) == 0,
        "Desert's unobserved old pool placeholders leave the ordinary pool");
  const auto concentrated = fixture("desert", "desert:1;fire_ant_burrow:0.025");
  check(std::abs(weight(concentrated.spawn_areas().front(), w::Mob::fire_ant_burrow) -
                 (40 / desert_total + .025)) < 1e-12,
        "explicit TMJ burrow additions retain their weight alongside the ordinary pool");

  const auto factory = fixture("factory", "factory");
  const auto& rooms = factory.spawn_areas().front();
  constexpr double factory_total = 1570;
  check(std::abs(weight(rooms, w::Mob::wasp_mecha) - 613 / factory_total) < 1e-12 &&
            std::abs(weight(rooms, w::Mob::spider_mecha) - 516 / factory_total) < 1e-12 &&
            std::abs(weight(rooms, w::Mob::crab_mecha) - 298 / factory_total) < 1e-12 &&
            std::abs(weight(rooms, w::Mob::mecha_flower) - 108 / factory_total) < 1e-12 &&
            std::abs(weight(rooms, w::Mob::barrel) - 35 / factory_total) < 1e-12,
        "Factory's regular rooms follow the recording-calibrated encounter weights");
  const auto entrance = fixture(
      "garden", "mecha_flower:1;wasp_mecha:4;spider_mecha:4;crab_mecha:2;barrel:0.2;");
  check(std::abs(weight(entrance.spawn_areas().front(), w::Mob::wasp_mecha) - 4) < 1e-12 &&
            std::abs(weight(entrance.spawn_areas().front(), w::Mob::barrel) - .2) < 1e-12,
        "the named factory pool does not rewrite the explicit Garden entrance list");
  const auto ocean = fixture("ocean", "ocean");
  const auto& sea = ocean.spawn_areas().front();
  constexpr double ocean_total = 180.0 * 7 + 2.0;
  for (const auto kind : {w::Mob::bubble, w::Mob::jellyfish, w::Mob::sponge, w::Mob::shell,
                          w::Mob::starfish, w::Mob::crab, w::Mob::leech}) {
    check(std::abs(weight(sea, kind) - 180.0 / ocean_total) < 1e-12,
          "Ocean base biome mobs retain equal relative weights alongside rare divers");
  }
  check(std::abs(weight(sea, w::Mob::ant_soldier_diver) - 2.0 / ocean_total) < 1e-12,
        "Ocean biome pool includes rare Ant Soldier Diver spawns");
  const auto sewers = fixture("fixture", "sewers");
  const auto& sewer_choices = sewers.spawn_areas().front().mobs;
  for (const auto& choice : sewer_choices) {
    check(std::abs(choice.weight * static_cast<double>(sewer_choices.size()) - 1) < 1e-12,
          "other biome pools retain their existing equal weights");
  }
  const auto dedup = fixture("garden", "ladybug:1;bee:2;ladybug:0.5");
  check(dedup.spawn_areas().front().mobs.size() == 2 &&
            std::abs(weight(dedup.spawn_areas().front(), w::Mob::ladybug) - 1.5) < 1e-12 &&
            std::abs(weight(dedup.spawn_areas().front(), w::Mob::bee) - 2.0) < 1e-12,
        "duplicate spawn mob entries in an area merge into one combined weight");
}

void sample_pool(std::string_view biome, std::size_t expected_capacity,
                 const std::shared_ptr<const w::WorldCatalog>& catalog) {
  const auto map = std::make_shared<const w::GardenMap>(fixture(biome, biome));
  std::map<w::Mob, std::size_t> counts;
  std::size_t heads{}, segments{};
  for (std::uint64_t seed = 1; seed <= 128; ++seed) {
    w::WorldInstance world(core::WorldInstanceId(1), map, seed, catalog);
    world.step(0.05);
    const auto zone = world.spawn_area_status().front();
    check(zone.capacity == expected_capacity && zone.population == zone.capacity,
          "recording-calibrated density fills the expected independent-head population");
    std::size_t natural_heads{};
    for (const auto& entity : world.visible_entities()) {
      if (entity.kind != w::EntityKind::mob) {
        continue;
      }
      if (world.profile(entity.id)->segment) {
        ++segments;
        check(entity.mob == (biome == "garden" ? w::Mob::centipede_body
                              : biome == "desert" ? w::Mob::centipede_desert_body
                                                  : w::Mob::centipede_evil_body),
              "natural Centipede chains retain the correct native body identity");
      } else {
        ++counts[entity.mob];
        ++heads;
        ++natural_heads;
      }
    }
    check(natural_heads == zone.population, "chain segments never become independent spawn slots");
  }
  const auto& area = map->spawn_areas().front();
  for (const auto& choice : area.mobs) {
    const double observed = static_cast<double>(counts[choice.kind]) / static_cast<double>(heads);
    check(std::abs(observed - choice.weight) < 0.025,
          std::string(biome) + " sampled ratio disagrees with the configured pool: " +
              std::string(w::mob_sid(choice.kind)));
  }
  const auto centipede = biome == "garden" ? w::Mob::centipede
                          : biome == "desert" ? w::Mob::centipede_desert
                                              : w::Mob::centipede_evil;
  const double fraction = static_cast<double>(counts[centipede]) / static_cast<double>(heads);
  check(fraction > 0.015 && fraction < 0.04 && segments > 0,
        "Centipedes remain a rare, nonzero share of natural head spawns");
  if (biome == "jungle") {
    check(counts[w::Mob::centipede] == 0, "Jungle never spawns Garden Centipedes");
  }
  if (biome == "desert") {
    check(counts[w::Mob::fire_ant_burrow] > 0,
          "Fire Ant Burrows naturally spawn without requiring a special TMJ zone");
  }
  std::cout << biome << " sampled heads=" << heads << " centipedes=" << counts[centipede]
            << " segments=" << segments << '\n';
}

void original_map_pools() {
  for (const std::string biome : {"garden", "jungle"}) {
    const auto path =
        std::string(WORLD_SOURCE_ROOT) + "/data/maps/world/" + biome + ".compiled.json";
    const auto map = w::GardenMap::load(path);
    for (const auto& area : map.spawn_areas()) {
      if (biome == "jungle") {
        check(weight(area, w::Mob::centipede) == 0,
              "original Jungle zones use no Garden Centipedes");
      } else {
        const bool has_centipede = weight(area, w::Mob::centipede) > 0;
        check(!has_centipede ||
                  (weight(area, w::Mob::spider) > 0 && weight(area, w::Mob::hornet) > 0),
              "all original Garden pool zones include Spider and Hornet");
      }
    }
  }
  const auto factory = w::GardenMap::load(
      std::string(WORLD_SOURCE_ROOT) + "/data/maps/world/factory.compiled.json");
  bool found_ordinary_room = false;
  for (const auto& area : factory.spawn_areas()) {
    double total{};
    for (const auto& choice : area.mobs) {
      total += choice.weight;
    }
    if (weight(area, w::Mob::wasp_mecha) > 0) {
      found_ordinary_room = true;
      check(std::abs(weight(area, w::Mob::wasp_mecha) / total - 613.0 / 1570.0) < 1e-12 &&
                std::abs(weight(area, w::Mob::barrel) / total - 35.0 / 1570.0) < 1e-12,
            "compiled Factory rooms use the recording-calibrated ratios");
    }
    check(total > 0, "every Factory spawn area has positive total weight");
  }
  check(found_ordinary_room, "compiled Factory map retains its regular encounter pool");
}
}  // namespace

int main() {
  try {
    pool_contract();
    original_map_pools();
    const auto catalog = std::make_shared<const w::WorldCatalog>(
        w::WorldCatalog::load(std::string(WORLD_SOURCE_ROOT) + "/data/catalog/catalog.json"));
    sample_pool("garden", 32, catalog);
    sample_pool("jungle", 34, catalog);
    sample_pool("desert", 35, catalog);
    balanced_supers(catalog);
    configurable_population(catalog);
    failed_spawn_retries(catalog);
    player_spawn_exclusion(catalog);
    w::WorldInstance unchanged(core::WorldInstanceId(1), fixture("fixture", "rock"), 1, catalog);
    check(unchanged.spawn_area_status().front().capacity == 35,
          "other maps keep the previous area-to-population scale");
    // Per-zone spawn overrides (density_scale, capacity_override, delay, difficulty_offset, trim)
    // and skinny diagonal polygon triangulation sampling.
    {
      auto tuning = unchanged.gameplay_tuning();
      const auto zone_id = unchanged.spawn_area_status().front().id;
      core::SpawnZoneOverride ov;
      ov.capacity_override = 12;
      ov.extra_spawn_delay = 5.0;
      ov.difficulty_offset = 10.0;
      tuning.spawn_zone_overrides[zone_id] = ov;
      unchanged.set_gameplay_tuning(tuning);
      auto st = unchanged.spawn_area_status().front();
      check(st.capacity == 12 && st.default_capacity == 35 && st.has_override &&
                std::abs(st.effective_extra_spawn_delay - 5.0) < 1e-9,
            "per-zone capacity_override and delay take effect immediately");
      unchanged.step(0.05);
      check(unchanged.spawn_area_status().front().population == 12,
            "zone spawns up to its custom capacity_override");
      // Lower capacity to 4 and trim excess wild mobs.
      tuning.spawn_zone_overrides[zone_id].capacity_override = 4;
      unchanged.set_gameplay_tuning(tuning);
      const auto trimmed = unchanged.trim_excess_spawn_mobs(zone_id, false);
      check(trimmed == 8 && unchanged.spawn_area_status().front().population == 4,
            "trim_excess_spawn_mobs removes exact excess wild mobs in lowered zone");
      // Density scale = 0 disables zone spawning completely.
      tuning.spawn_zone_overrides[zone_id] = core::SpawnZoneOverride{0.0, std::nullopt, std::nullopt, std::nullopt};
      unchanged.set_gameplay_tuning(tuning);
      check(unchanged.spawn_area_status().front().capacity == 0,
            "density_scale=0 disables spawning in the overridden zone");
      // Skinny diagonal corridor polygon (area/bounds < 0.05) must still sample cleanly inside.
      auto thin_map = w::GardenMap::load_from_text(R"({
        "schema":"world.compiled-map/1","mapId":"thin_fixture","source":{"sha256":"test"},
        "grid":{"width":64,"height":64,"tileWidth":64},
        "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "spawn":[500,500],"collision":[],
        "spawnAreas":[{
          "id":"thin/1","mobs":"rock:1;","density":1,"difficulty":0,"team":0,"extraSpawnDelay":0,
          "bounds":{"minX":200,"minY":200,"maxX":3800,"maxY":3800},
          "points":[[200,200],[280,200],[3800,3720],[3800,3800],[3720,3800],[200,280]],
          "shape":{"kind":"polygon","points":[[200,200],[280,200],[3800,3720],[3800,3800],[3720,3800],[200,280]]}
        }],
        "checkpoints":[],"warps":[],"respawnAreas":[]
      })");
      w::WorldInstance thin_world(core::WorldInstanceId(2), std::move(thin_map), 7, catalog);
      thin_world.step(0.05);
      check(thin_world.spawn_area_status().front().population >= 1 &&
                thin_world.spawn_area_status().front().blocked_attempts == 0,
            "skinny diagonal spawn polygon triangulates and spawns without starving");

      // Per-zone custom mob_weights override: disable rock (0), add ladybug (100), verify JSON round-trip and live spawns.
      core::GameplayTuning mw_tuning;
      core::SpawnZoneOverride mw_ov;
      mw_ov.capacity_override = 6;
      mw_ov.mob_weights = {{"rock", 0.0}, {"ladybug", 100.0}};
      mw_tuning.spawn_zone_overrides["thin/1"] = mw_ov;
      const auto parsed_tuning = core::GameplayTuning::parse_persisted_json(mw_tuning.to_json());
      check(parsed_tuning == mw_tuning &&
                parsed_tuning.spawn_zone_overrides.at("thin/1").mob_weights.at("rock") == 0.0 &&
                parsed_tuning.spawn_zone_overrides.at("thin/1").mob_weights.at("ladybug") == 100.0,
            "SpawnZoneOverride::mob_weights must survive GameplayTuning JSON round-trip");
      auto custom_map = w::GardenMap::load_from_text(R"({
        "schema":"world.compiled-map/1","mapId":"weight_fixture","source":{"sha256":"test"},
        "grid":{"width":64,"height":64,"tileWidth":64},
        "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
        "spawn":[500,500],"collision":[],
        "spawnAreas":[{
          "id":"thin/1","mobs":"rock:10;bee:5;","density":1,"difficulty":0,"team":0,"extraSpawnDelay":0,
          "bounds":{"minX":400,"minY":400,"maxX":3600,"maxY":3600},
          "points":[[400,400],[3600,400],[3600,3600],[400,3600]],
          "shape":{"kind":"polygon","points":[[400,400],[3600,400],[3600,3600],[400,3600]]}
        }],
        "checkpoints":[],"warps":[],"respawnAreas":[]
      })");
      mw_tuning.spawn_zone_overrides["thin/1"].mob_weights["bee"] = 0.0;
      w::WorldInstance weight_world(core::WorldInstanceId(3), std::move(custom_map), 11, catalog);
      weight_world.set_gameplay_tuning(mw_tuning);
      weight_world.step(0.05);
      std::size_t spawned_ladybugs = 0, spawned_others = 0;
      for (const auto& entry : weight_world.visible_entities()) {
        if (const auto* prof = weight_world.profile(entry.id); prof && prof->kind == w::EntityKind::mob) {
          if (prof->mob == w::Mob::ladybug) ++spawned_ladybugs;
          else ++spawned_others;
        }
      }
      check(spawned_ladybugs == 6 && spawned_others == 0,
            "per-zone mob_weights override must disable 0-weight mobs and spawn added/weighted mobs exclusively");
    }
    // Natural Ghost & Square spawning on maps with ghosts=true property.
    {
      auto ghost_map = std::make_shared<const w::GardenMap>(w::GardenMap::load_from_text(R"({
        "schema":"world.compiled-map/1","mapId":"ghost_fixture","source":{"sha256":"test"},
        "properties":[{"name":"ghosts","type":"bool","value":true}],
        "grid":{"width":64,"height":64,"tileWidth":64},
        "bounds":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
        "playableRegion":{"minX":0,"minY":0,"maxX":8192,"maxY":8192},
        "spawn":[500,500],"collision":[],
        "spawnAreas":[{
          "id":"g/1","mobs":"ladybug:1;","density":4,"difficulty":0,"team":0,"extraSpawnDelay":0,
          "bounds":{"minX":400,"minY":400,"maxX":7600,"maxY":7600},
          "points":[[400,400],[7600,400],[7600,7600],[400,7600]],
          "shape":{"kind":"polygon","points":[[400,400],[7600,400],[7600,7600],[400,7600]]}
        }],
        "checkpoints":[],"warps":[],"respawnAreas":[]
      })"));
      check(ghost_map->ghosts_enabled(),
            "map properties ghosts=true must enable natural ghost/square spawns");
      check(w::natural_square_replace_chance == 0.00001,
            "Square natural spawn replacement chance must match official 0.001% (1/100,000)");
      check(w::resolve_natural_rare_variant(w::Mob::ladybug, 0.001499) == w::Mob::ghost &&
                w::resolve_natural_rare_variant(w::Mob::ladybug, 0.001500) == w::Mob::square &&
                w::resolve_natural_rare_variant(w::Mob::ladybug, 0.0015099) == w::Mob::square &&
                w::resolve_natural_rare_variant(w::Mob::ladybug, 0.001510) == w::Mob::ladybug,
            "resolve_natural_rare_variant must select Ghost (<0.15%) and Square (next 0.001%)");
      bool saw_ghost = false;
      int total_mobs = 0;
      int total_squares = 0;
      for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        w::WorldInstance gw(core::WorldInstanceId(10 + seed), ghost_map, seed, catalog);
        gw.step(0.05);
        for (const auto& e : gw.visible_entities()) {
          if (e.kind != w::EntityKind::mob) continue;
          ++total_mobs;
          if (e.mob == w::Mob::ghost) saw_ghost = true;
          if (e.mob == w::Mob::square) ++total_squares;
        }
      }
      check(saw_ghost, "ghosts-enabled maps must naturally spawn Ghost rare mobs");
      check(total_mobs > 500 && total_squares <= 2,
            "Square natural spawn rate must remain ultra-rare (~1/100,000)");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

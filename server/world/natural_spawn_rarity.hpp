#pragma once

#include "world/garden_map.hpp"

namespace florr::world {

inline constexpr double super_to_eternal_chance = 0.05;
inline constexpr double natural_ghost_replace_chance = 0.0015;
// Official florr.io wiki (Square_(Mob).md): 0.001% (1 / 100,000) per natural mob spawn.
inline constexpr double natural_square_replace_chance = 0.00001;

[[nodiscard]] inline Mob resolve_natural_rare_variant(Mob base_kind, double sample) {
  if (base_kind == Mob::ghost || base_kind == Mob::square) return base_kind;
  if (sample < natural_ghost_replace_chance) return Mob::ghost;
  if (sample < natural_ghost_replace_chance + natural_square_replace_chance) return Mob::square;
  return base_kind;
}

[[nodiscard]] inline bool natural_spawn_area_allows_eternal(const MapSpawnArea& area) {
  // A forced rarity is exact. A cap at Super or below also forbids promotion.
  return !area.force_rarity && (!area.max_rarity || *area.max_rarity >= Rarity::eternal);
}

struct NaturalSpawnRarity {
  Rarity rarity{Rarity::common};
  // An Eternal promoted from a natural Super still occupies the Super slot.
  bool consumes_super_slot{};
};

[[nodiscard]] inline NaturalSpawnRarity resolve_natural_spawn_rarity(
    Rarity selected, bool has_eternal_data, bool area_allows_eternal, double sample) {
  const bool consumes_super_slot = selected == Rarity::super;
  if (consumes_super_slot && has_eternal_data && area_allows_eternal &&
      sample < super_to_eternal_chance) {
    return {Rarity::eternal, true};
  }
  return {selected, consumes_super_slot};
}

}  // namespace florr::world

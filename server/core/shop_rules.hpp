#pragma once

#include <array>
#include <cstdint>
#include <map>

namespace florr::core {

// Compiled once from the content catalog (and optionally overridden by
// GameplayTuning). A zero price excludes that rarity from the shop;
// indices 0..9 represent Common(0) through Unique(9).
inline constexpr std::size_t shop_rarity_count = 10;

struct ShopPetalRules {
  std::array<std::uint32_t, shop_rarity_count> prices{};
  // Indices 0..9 represent Common(0)..Unique(9) eligibility in random shop rotation.
  std::array<bool, shop_rarity_count> random_eligible{};
  bool magic{};
};

using ShopRules = std::map<std::uint32_t, ShopPetalRules>;

}  // namespace florr::core

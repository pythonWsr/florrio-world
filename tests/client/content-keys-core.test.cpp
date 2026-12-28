#include "core/content_keys.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <string_view>

using namespace florr::client::core;

namespace {

constexpr std::string_view kPetals =
    "none basic light rock square rose stinger iris wing missile grapes cactus "
    "faster bubble pollen dandelion beetle_egg antennae heavy yin_yang web honey "
    "leaf salt rice corn sand pincer yucca magnet yggdrasil starfish pearl "
    "lightning jelly claw shell cutter dahlia uranium sponge soil fang third_eye "
    "peas stick clover powder air basil orange ant_egg poo relic lotus bulb "
    "cotton carrot bone plank tomato mark rubber blood_stinger bur root ankh "
    "dice talisman battery amulet compass disc shovel coin chip card moon privet "
    "glass corruption orb blueberries magic_cotton magic_stinger magic_leaf "
    "magic_cactus magic_eye magic_missile magic_stick coral magic_bubble nazar "
    "mimic mjolnir mecha_missile wax golden_leaf cog monstera mecha_antennae laser "
    "domino bandage pharaoh_crown totem triangle electric_web sacrifice sawblade "
    "clay dust broccoli lentil dead_leaf splitter goggles bean champion_crown";

constexpr std::string_view kMobs =
    "none rock cactus ladybug bee ant_baby ant_worker ant_soldier ant_queen "
    "ant_hole beetle hornet centipede centipede_body centipede_evil "
    "centipede_evil_body centipede_desert centipede_desert_body square "
    "ladybug_dark ladybug_shiny spider scorpion fire_ant_soldier fire_ant_burrow "
    "sandstorm bubble bumble_bee shell starfish crab jellyfish digger sponge "
    "leech leech_body dandelion fire_ant_baby fire_ant_worker fire_ant_queen "
    "ant_egg fire_ant_egg fly leafbug mantis termite_baby termite_worker "
    "termite_soldier termite_overmind termite_mound termite_egg bush roach moth "
    "firefly beetle_hel wasp dummy spider_hel centipede_hel centipede_hel_body "
    "wasp_hel trader gambler oracle firefly_magic titan beetle_nazar worm "
    "worm_guts mecha_flower wasp_mecha spider_mecha leafbug_shiny crab_mecha "
    "assembler barrel beetle_mummy beetle_pharaoh tomb silverfish garbage "
    "ant_soldier_diver ghost crystal";

constexpr std::string_view kRarities =
    "common unusual rare epic legendary mythic ultra super eternal unique";

using Lookup = std::string_view (*)(std::uint32_t) noexcept;

void check_all(Lookup lookup, std::string_view expected, std::uint32_t count) {
  std::array<std::string_view, 119> seen{};
  for (std::uint32_t id = 0; id < count; ++id) {
    assert(!expected.empty());
    const std::size_t end = expected.find(' ');
    const std::string_view key = expected.substr(0, end);
    assert(lookup(id) == key);
    assert(lookup(id).data() == lookup(id).data());
    for (std::uint32_t previous = 0; previous < id; ++previous) {
      assert(seen[previous] != key);
    }
    seen[id] = key;
    if (end == std::string_view::npos) {
      expected = {};
    } else {
      expected.remove_prefix(end + 1);
    }
  }
  assert(expected.empty());
  assert(lookup(count).empty());
  assert(lookup(count + 1).empty());
  assert(lookup(std::numeric_limits<std::uint32_t>::max()).empty());
}

}  // namespace

int main() {
  check_all(petal_key, kPetals, 119);
  check_all(mob_key, kMobs, 85);
  check_all(rarity_key, kRarities, 10);
}

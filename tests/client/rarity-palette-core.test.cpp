#include "ui/rarity_palette.hpp"

#include <array>
#include <cassert>
#include <cstdint>

namespace ui = florr::client::ui;

int main() {
  constexpr std::array<ui::RarityColor, 10> expected{{
      {126, 239, 109}, {255, 230, 93}, {77, 82, 227}, {134, 31, 222},
      {222, 31, 31}, {31, 219, 222}, {255, 43, 117}, {43, 255, 163},
      {238, 238, 238}, {85, 85, 85},
  }};
  assert(ui::common_rarity_color() == expected.front());
  for (unsigned rarity = 0; rarity < 256; ++rarity) {
    const auto color = ui::rarity_color(static_cast<std::uint8_t>(rarity));
    if (rarity < expected.size()) {
      assert(color && *color == expected[rarity]);
      auto copy = *color;
      copy[0] ^= 255;
      assert(ui::rarity_color(static_cast<std::uint8_t>(rarity)) == color);
      assert(copy != *color);
    } else {
      assert(!color);
    }
  }
}

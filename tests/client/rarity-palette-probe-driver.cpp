#include "ui/rarity_palette.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>

namespace ui = florr::client::ui;

int main() {
  unsigned rarity{};
  while (std::cin >> rarity) {
    const auto color = rarity == 256
                           ? std::optional{ui::common_rarity_color()}
                           : ui::rarity_color(static_cast<std::uint8_t>(rarity));
    assert(color);
    std::cout << '[' << static_cast<unsigned>((*color)[0]) << ','
              << static_cast<unsigned>((*color)[1]) << ','
              << static_cast<unsigned>((*color)[2]) << "]\n";
  }
}

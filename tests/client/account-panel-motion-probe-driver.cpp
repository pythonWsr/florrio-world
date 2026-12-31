#include "ui/account_panel.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

float scalar() {
  std::uint32_t bits;
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

int main() {
  char kind;
  while (std::cin >> kind) {
    florr::client::ui::AccountPanelMotion motion{scalar()};
    if (kind == 'A') {
      const float elapsed = scalar();
      bool open;
      std::cin >> open;
      florr::client::ui::advance_account_panel(motion, elapsed, open);
      std::cout << std::bit_cast<std::uint32_t>(motion.alpha) << ' '
                << florr::client::ui::account_panel_visible(motion) << ' '
                << florr::client::ui::account_panel_interactive(motion, open)
                << '\n';
    } else if (kind == 'P') {
      bool touch;
      std::int32_t width, height;
      std::cin >> touch >> width >> height;
      const float measured_width = scalar();
      const auto result = florr::client::ui::place_account_panel(
          motion, touch, width, height, measured_width);
      std::cout << std::bit_cast<std::uint32_t>(
          touch ? result.origin.y : result.origin.x) << '\n';
    } else {
      return 1;
    }
  }
}

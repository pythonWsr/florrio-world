#include "ui/changelog_page.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

int main() {
  std::uint32_t alpha_bits;
  std::uint32_t elapsed_bits;
  bool open;
  while (std::cin >> std::hex >> alpha_bits >> elapsed_bits >> open) {
    florr::client::ui::ChangelogPanelMotion motion{
        std::bit_cast<float>(alpha_bits)};
    florr::client::ui::advance_changelog_panel(
        motion, std::bit_cast<float>(elapsed_bits), open);
    std::cout << std::hex << std::bit_cast<std::uint32_t>(motion.alpha) << ' '
              << florr::client::ui::changelog_panel_visible(motion) << ' '
              << florr::client::ui::changelog_panel_interactive(motion, open)
              << '\n';
  }
}

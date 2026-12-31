#include "ui/rarity_palette.hpp"

namespace florr::client::ui {
namespace {

constexpr std::array<RarityColor, 10> colors{{
    {126, 239, 109},
    {255, 230, 93},
    {77, 82, 227},
    {134, 31, 222},
    {222, 31, 31},
    {31, 219, 222},
    {255, 43, 117},
    {43, 255, 163},
    {238, 238, 238},
    {85, 85, 85},
}};

}  // namespace

RarityColor common_rarity_color() noexcept {
  return colors.front();
}

std::optional<RarityColor> rarity_color(std::uint8_t rarity) noexcept {
  if (rarity >= colors.size()) return std::nullopt;
  return colors[rarity];
}

}  // namespace florr::client::ui

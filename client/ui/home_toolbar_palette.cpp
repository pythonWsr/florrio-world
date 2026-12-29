#include "ui/home_toolbar_palette.hpp"

#include "ui/home_toolbar.hpp"

namespace florr::client::ui {
namespace {

constexpr std::array<HomeToolbarColor, 11> kFixedColors{{
    {219, 90, 90},
    {90, 159, 219},
    {170, 170, 170},
    {142, 107, 181},
    {219, 90, 90},
    {31, 219, 222},
    {219, 215, 75},
    {126, 239, 109},
    {155, 181, 107},
    {88, 101, 242},
    {0, 202, 252},
}};

}  // namespace

std::optional<HomeToolbarColor> home_toolbar_fixed_color(
    std::size_t slot) noexcept {
  if (slot == 0 || slot > kFixedColors.size()) return std::nullopt;
  return kFixedColors[slot - 1];
}

std::optional<HomeToolbarColor> home_toolbar_color(
    const HomeToolbarDescriptor& descriptor) noexcept {
  if (descriptor.color) return descriptor.color(descriptor.context);
  return home_toolbar_fixed_color(descriptor.slot);
}

}  // namespace florr::client::ui

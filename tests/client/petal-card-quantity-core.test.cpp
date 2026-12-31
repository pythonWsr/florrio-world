#include "ui/petal_card_quantity.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <string>

namespace {

double width(void*, std::string_view text, float) noexcept {
  return static_cast<double>(text.size());
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  ui::TooltipQuantityFormatter formatter(catalog);
  render::TextMeasurer measurer({.width = width, .cache_measurements = true});
  render::MeasuredText text("x1", 24);
  assert(measurer.width(text) == 2);
  assert(!ui::update_petal_card_quantity(text, formatter, 1, 0));
  assert(text.cached());
  assert(ui::update_petal_card_quantity(text, formatter, 1001, 2));
  assert(text.text() == "1.0k/2");
  assert(!text.cached());
  assert(text.font_size() == 24);
  assert(ui::update_petal_card_quantity(text, formatter, -1, -1));
  assert(text.text() == "x-1");

  std::string source = "UI/Tooltip/Grouping=10\nUI/Tooltip/Group0=before";
  source += '\0';
  source += "after{0}\nUI/Tooltip/Group1={0}k\nUI/Tooltip/Group2={0}m\n";
  catalog.load("en_US", "quantity-fixture.txt", source);
  assert(ui::update_petal_card_quantity(text, formatter, 1, 2));
  assert(text.text() == "before/before");
  assert(ui::update_petal_card_quantity(text, formatter, 12, 0));
  assert(text.text() == "xbefore");

  const auto placement = ui::petal_card_quantity_placement(70);
  assert(placement.x == 27);
  assert(placement.y == static_cast<float>(70.0 * -0.36666));
  assert(placement.rotation == 0x1.921fb6p-2f);
  assert(std::isnan(ui::petal_card_quantity_placement(
      std::numeric_limits<float>::quiet_NaN()).x));
}

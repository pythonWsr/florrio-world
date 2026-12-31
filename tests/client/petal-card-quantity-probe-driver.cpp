#include "ui/petal_card_quantity.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

std::string read_bytes() {
  std::string token, result;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    result.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return result;
}

double width(void*, std::string_view, float) noexcept { return 0; }

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  std::string locale;
  unsigned count;
  while (std::cin >> locale >> count) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::TooltipQuantityFormatter formatter(catalog);
    render::TextMeasurer measurer({.width = width, .cache_measurements = true});
    for (unsigned row = 0; row < count; ++row) {
      unsigned update, cached, draw_cached;
      std::int32_t quantity, secondary;
      std::uint32_t side, font;
      std::cin >> update >> quantity >> secondary >> side >> font >> cached >> draw_cached;
      const auto initial = read_bytes();
      if (update) {
        std::string source;
        for (const auto key : {"Grouping", "Group0", "Group1", "Group2"}) {
          source += "UI/Tooltip/";
          source += key;
          source += '=';
          source += read_bytes();
          source += '\n';
        }
        catalog.load("quantity_fixture", "quantity-fixture.txt", source);
        if (!catalog.select_locale("quantity_fixture")) return 1;
      }
      render::MeasuredText text(initial, std::bit_cast<float>(font));
      if (cached) (void)measurer.width(text);
      if (ui::update_petal_card_quantity(text, formatter, quantity, secondary))
        draw_cached = 0;
      const auto placement = ui::petal_card_quantity_placement(std::bit_cast<float>(side));
      std::cout << "[\"";
      for (const auto byte : text.text())
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<unsigned>(static_cast<unsigned char>(byte));
      std::cout << std::dec << "\"," << text.cached() << ',' << draw_cached << ','
                << std::bit_cast<std::uint32_t>(text.font_size()) << ','
                << std::bit_cast<std::uint32_t>(placement.x) << ','
                << std::bit_cast<std::uint32_t>(placement.y) << ','
                << std::bit_cast<std::uint32_t>(placement.rotation) << "]\n";
    }
  }
}

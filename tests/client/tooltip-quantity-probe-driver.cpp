#include "ui/tooltip_quantity.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>

namespace {

std::string read_bytes() {
  std::string token, result;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    result.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return result;
}

void load(florr::client::core::LocalizationCatalog& catalog,
          std::string_view locale) {
  std::string source;
  for (const auto key : {"Grouping", "Group0", "Group1", "Group2"}) {
    source += "UI/Tooltip/";
    source += key;
    source += '=';
    source += read_bytes();
    source += '\n';
  }
  catalog.load(locale, "quantity-fixture.txt", source);
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace ui = florr::client::ui;
  std::string locale;
  unsigned count;
  while (std::cin >> locale >> count) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::TooltipQuantityFormatter owner(catalog);
    for (unsigned row = 0; row < count; ++row) {
      unsigned update;
      std::int32_t quantity;
      std::cin >> update >> quantity;
      if (update) load(catalog, locale);
      const auto value = owner.format(quantity);
      std::array<unsigned char, 32> output;
      output.fill(0xa5);
      std::copy(value.begin(), value.end(), output.begin());
      output[value.size()] = 0;
      std::cout << '"';
      for (const auto byte : output)
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<unsigned>(byte);
      std::cout << std::dec << "\"\n";
    }
  }
}

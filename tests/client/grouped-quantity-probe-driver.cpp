#include "ui/grouped_quantity.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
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

void load(florr::client::core::LocalizationCatalog& catalog,
          const std::string& locale) {
  std::string source;
  for (const auto key : {"Grouping", "Group0", "Group1", "Group2", "Group3"}) {
    source += "UI/Tooltip/";
    source += key;
    source += '=';
    source += read_bytes();
    source += '\n';
  }
  catalog.load(locale, "grouped-quantity-fixture.txt", source);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--libc-probe") {
    char buffer[64]{};
    std::snprintf(buffer, sizeof(buffer), "%.0f",
        std::bit_cast<double>(std::uint64_t{0xfff8000000000000}));
    std::cout << "{\"negativeNan\":" << std::quoted(buffer) << "}\n";
    return 0;
  }
  namespace core = florr::client::core;
  namespace ui = florr::client::ui;
  std::string locale;
  unsigned count;
  while (std::cin >> locale >> count) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::GroupedQuantityFormatter formatter(catalog);
    for (unsigned row = 0; row < count; ++row) {
      unsigned update;
      std::uint32_t capacity;
      std::uint64_t bits;
      std::cin >> update >> capacity >> bits;
      if (update) {
        load(catalog, "grouped_fixture");
        if (!catalog.select_locale("grouped_fixture")) return 1;
      }
      const auto text = formatter.format(std::bit_cast<double>(bits), capacity);
      std::array<unsigned char, 512> output;
      output.fill(0xa5);
      if (capacity) {
        if (text.size() >= output.size()) return 2;
        std::copy(text.begin(), text.end(), output.begin());
        output[text.size()] = 0;
      }
      const auto observed = std::min(capacity, std::uint32_t{384}) + 8;
      std::cout << '"';
      for (unsigned index = 0; index < observed; ++index)
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<unsigned>(output[index]);
      std::cout << std::dec << "\"\n";
    }
  }
}

#include "ui/inventory_search.hpp"

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace florr::client;

namespace {
std::string unhex(std::string_view input) {
  if (input == "-") return {};
  const auto digit = [](char value) {
    return value <= '9' ? value - '0' : value - 'a' + 10;
  };
  std::string result;
  for (std::size_t at = 0; at < input.size(); at += 2)
    result += char(digit(input[at]) * 16 + digit(input[at + 1]));
  return result;
}

void hex(std::string_view text) {
  constexpr char digits[] = "0123456789abcdef";
  std::cout << '"';
  for (const unsigned char byte : text)
    std::cout << digits[byte >> 4] << digits[byte & 15];
  std::cout << '"';
}
}

int main() {
  std::string locale;
  std::size_t count;
  while (std::cin >> locale >> count) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    std::vector<std::string> queries;
    std::string encoded;
    for (std::size_t index = 0; index < count; ++index) {
      if (!(std::cin >> encoded)) return 1;
      queries.push_back(unhex(encoded));
    }
    ui::InventorySearch search;
    std::cout << "{\"texts\":[";
    for (std::uint8_t type = 0; type <= 118; ++type) {
      for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
        if (type || rarity) std::cout << ',';
        hex(search.search_text({type, rarity}, catalog));
      }
    }
    std::cout << "],\"queries\":[";
    for (std::size_t index = 0; index < queries.size(); ++index) {
      if (index) std::cout << ',';
      search.set_query(queries[index]);
      hex(search.query());
    }
    std::cout << "],\"matches\":\"";
    for (const auto& query : queries) {
      search.set_query(query);
      for (std::uint8_t type = 0; type <= 118; ++type)
        for (std::uint8_t rarity = 0; rarity < 10; ++rarity)
          std::cout << int(search.matches({type, rarity}, catalog));
    }
    std::cout << "\"}\n";
  }
}

#include "ui/inventory_type_order.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

using namespace florr::client;

namespace {
void quoted_hex(std::string_view value) {
  constexpr char digits[] = "0123456789abcdef";
  std::cout << '"';
  for (const unsigned char byte : value)
    std::cout << digits[byte >> 4] << digits[byte & 15];
  std::cout << '"';
}
}

int main() {
  for (const auto locale : {"en_US", "ja_JP", "pt_BR", "ru_RU",
                            "vi_VN", "zh_CN", "zh_TW"}) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::InventoryTypeOrder cache;
    std::cout << "{\"order\":[";
    bool first = true;
    for (const auto type : cache.types(catalog)) {
      if (!first) std::cout << ',';
      first = false;
      std::cout << unsigned(type);
    }
    std::cout << "],\"names\":[";
    std::array<std::string, 119> keys;
    for (std::uint8_t type = 1; type <= 118; ++type) {
      if (type > 1) std::cout << ',';
      const std::array<net::TranslationArgument, 1> arguments{
          net::TranslationEntity{net::TranslationEntity::Kind::petal, type, 0}};
      std::cout << "{\"text\":";
      quoted_hex(catalog.translate("UI/Petal/SortName", arguments).text);
      std::cout << ",\"key\":";
      keys[type] = ui::inventory_type_sort_key(catalog, type);
      quoted_hex(keys[type]);
      std::cout << '}';
    }
    std::cout << "],\"comparisons\":\"";
    for (std::uint8_t first_type = 1; first_type <= 118; ++first_type)
      for (std::uint8_t second = 1; second <= 118; ++second)
        std::cout << int(ui::inventory_sort_key_less(keys[first_type], keys[second]));
    std::cout << "\",\"uniqueMjolnir\":";
    const std::array<net::TranslationArgument, 1> unique{
        net::TranslationEntity{net::TranslationEntity::Kind::petal, 94, 9}};
    quoted_hex(catalog.translate("UI/Petal/SortName", unique).text);
    std::cout << "}\n";
  }
}

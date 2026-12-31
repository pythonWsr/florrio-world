#include "ui/inventory_cell.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>

using namespace florr::client;

namespace {

class Source final : public ui::InventoryCellSource {
 public:
  bool present{};
  std::array<std::uint32_t, 10> quantities{};
  std::array<std::uint32_t, 10> reservations{};
  std::array<unsigned, 10> matching{};

  bool matches(net::TypeRarity descriptor) override {
    return matching[descriptor.rarity] != 0;
  }
  bool profile_present() override { return present; }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    return quantities[descriptor.rarity];
  }
  std::uint32_t used(net::TypeRarity descriptor) override {
    return reservations[descriptor.rarity];
  }
};

}  // namespace

int main() {
  Source source;
  ui::InventoryCellState cell{{1, 0}, false, 1.0};
  bool reset;
  std::uint64_t scale_bits, delta_bits;
  unsigned rarity;
  while (std::cin >> reset >> scale_bits >> delta_bits >> cell.stacked >>
         rarity >> source.present) {
    cell.descriptor.rarity = static_cast<std::uint8_t>(rarity);
    if (reset) cell.scale = std::bit_cast<double>(scale_bits);
    for (auto& value : source.quantities) std::cin >> value;
    for (auto& value : source.reservations) std::cin >> value;
    for (auto& value : source.matching) std::cin >> value;
    const auto result = ui::update_inventory_cell_scale(
        cell, source, std::bit_cast<double>(delta_bits));
    std::cout << '[' << result.eligible << ',' << result.higher_available << ','
              << result.draw_content << ','
              << '"' << std::bit_cast<std::uint64_t>(cell.scale) << "\"]\n";
  }
}

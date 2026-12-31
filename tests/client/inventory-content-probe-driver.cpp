#include "ui/inventory_content.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>

using namespace florr::client;

namespace {
void cell(const ui::InventoryCellState& value) {
  std::cout << '[' << unsigned(value.descriptor.type) << ','
            << unsigned(value.descriptor.rarity) << ',' << int(value.stacked)
            << ",\"" << std::bit_cast<std::uint64_t>(value.scale) << "\"]";
}
void mark(ui::InventoryCellState& value, std::uint64_t marker) {
  value.scale = std::bit_cast<double>(
      marker + value.descriptor.type * 10 + value.descriptor.rarity);
}
}

int main() {
  std::size_t frames;
  while (std::cin >> frames) {
    std::array<std::uint8_t, 118> order;
    unsigned type;
    for (auto& value : order) {
      if (!(std::cin >> type) || type > 118) return 1;
      value = static_cast<std::uint8_t>(type);
    }
    ui::InventoryContent content;
    for (std::size_t frame = 0; frame < frames; ++frame) {
      bool present;
      std::uint64_t marker;
      std::array<ui::InventoryOwnedQuantities, 119> quantities{};
      if (!(std::cin >> present >> marker)) return 1;
      for (auto& rarities : quantities)
        for (auto& count : rarities)
          if (!(std::cin >> count)) return 1;
      content.update(present, order, quantities);
      std::cout << "{\"rarities\":[";
      bool first_group = true;
      for (const auto& group : content.rarity_groups()) {
        if (!first_group) std::cout << ',';
        first_group = false;
        std::cout << '[';
        bool first_cell = true;
        for (const auto& value : group.cells) {
          if (!first_cell) std::cout << ',';
          first_cell = false;
          cell(*value);
          mark(*value, marker);
        }
        std::cout << ']';
      }
      std::cout << "],\"types\":[";
      first_group = true;
      for (const auto& group : content.type_groups()) {
        if (!first_group) std::cout << ',';
        first_group = false;
        std::cout << '[' << unsigned(group->type) << ",[";
        bool first_cell = true;
        for (auto& value : group->cells) {
          if (!first_cell) std::cout << ',';
          first_cell = false;
          cell(value);
          mark(value, marker);
        }
        std::cout << "]]";
      }
      std::cout << "]}\n";
    }
  }
}

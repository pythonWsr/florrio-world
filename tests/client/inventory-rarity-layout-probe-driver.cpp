#include "ui/inventory_rarity_layout.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>

using namespace florr::client;

namespace {

class Source final : public ui::InventoryCellSource {
 public:
  bool present{};
  std::array<ui::InventoryOwnedQuantities, 119> quantities{};
  std::array<ui::InventoryOwnedQuantities, 119> reservations{};
  std::array<std::array<bool, 10>, 119> matching{};
  bool matches(net::TypeRarity value) override {
    return matching[value.type][value.rarity];
  }
  bool profile_present() override { return present; }
  std::uint32_t owned(net::TypeRarity value) override {
    return quantities[value.type][value.rarity];
  }
  std::uint32_t used(net::TypeRarity value) override {
    return reservations[value.type][value.rarity];
  }
};

void extent(ui::CheckboxExtent value) {
  std::cout << std::bit_cast<std::uint32_t>(value.width) << ','
            << std::bit_cast<std::uint32_t>(value.height);
}

void size(ui::CheckboxSizeRange value) {
  extent(value.minimum); std::cout << ',';
  extent(value.preferred); std::cout << ',';
  extent(value.maximum);
}

void cell(const ui::InventoryGridCell& value) {
  std::cout << '[';
  extent(value.constraints.minimum); std::cout << ',';
  extent(value.constraints.maximum); std::cout << ',';
  size(value.size);
  std::cout << ']';
}

}  // namespace

int main() {
  unsigned type_count, group_count, frame_count;
  while (std::cin >> type_count >> group_count >> frame_count) {
    std::vector<std::uint8_t> order(118);
    for (auto& value : order) {
      unsigned type;
      std::cin >> type;
      value = static_cast<std::uint8_t>(type);
    }
    std::array<ui::InventoryRarityGroup, 10> groups;
    for (std::size_t index = 0; index < group_count; ++index) {
      auto& group = groups[index];
      group.rarity = static_cast<std::uint8_t>(9 - index);
      for (std::size_t cell_index = 0; cell_index < type_count; ++cell_index)
        group.cells.push_back(std::make_unique<ui::InventoryCellState>(
            ui::InventoryCellState{{order[cell_index], group.rarity}}));
    }
    ui::InventoryRarityStoreLayout layout;
    for (unsigned frame = 0; frame < frame_count; ++frame) {
      Source source;
      bool invalidate;
      unsigned entry_count, base_match;
      std::array<std::uint32_t, 4> constraints;
      std::cin >> invalidate >> source.present >> base_match;
      for (auto& value : constraints) std::cin >> value;
      for (auto& values : source.matching) values.fill(base_match != 0);
      std::cin >> entry_count;
      for (unsigned index = 0; index < entry_count; ++index) {
        unsigned type, rarity, matching;
        std::uint32_t owned, used;
        std::cin >> type >> rarity >> owned >> used >> matching;
        source.quantities[type][rarity] = owned;
        source.reservations[type][rarity] = used;
        source.matching[type][rarity] = matching != 0;
      }
      if (invalidate) layout.invalidate();
      const auto& measured = layout.measure(std::span(groups).first(group_count),
          order, {{std::bit_cast<float>(constraints[0]), std::bit_cast<float>(constraints[1])},
                  {std::bit_cast<float>(constraints[2]), std::bit_cast<float>(constraints[3])}},
          source);
      std::cout << "{\"size\":[";
      size(measured.size);
      std::cout << "],\"groups\":[";
      for (std::size_t index = 0; index < measured.count; ++index) {
        if (index) std::cout << ',';
        const auto& group = layout.group_layout(index);
        std::cout << "{\"group\":";
        cell(measured.groups[index]);
        std::cout << ",\"header\":";
        cell(group.metrics().header);
        std::cout << ",\"grid\":";
        cell(group.metrics().grid);
        std::cout << ",\"cells\":[";
        bool first = true;
        for (const auto& item : group.grid_metrics().cells) {
          if (!first) std::cout << ',';
          first = false;
          cell(item);
        }
        std::cout << "],\"rows\":[";
        first = true;
        for (const auto& row : group.grid_metrics().rows) {
          if (!first) std::cout << ',';
          first = false;
          std::cout << '[' << row.first << ',' << row.end << ',';
          extent(row.extent);
          std::cout << ']';
        }
        std::cout << "]}";
      }
      std::cout << "],\"headers\":[";
      for (std::size_t index = 0; index < group_count; ++index) {
        if (index) std::cout << ',';
        std::cout << ui::inventory_rarity_header_visible(groups[index].rarity, order, source);
      }
      std::cout << "]}\n";
    }
  }
}

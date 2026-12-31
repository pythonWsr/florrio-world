#include "ui/inventory_type_layout.hpp"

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

  bool matches(net::TypeRarity descriptor) override {
    return matching[descriptor.type][descriptor.rarity];
  }
  bool profile_present() override { return present; }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    return quantities[descriptor.type][descriptor.rarity];
  }
  std::uint32_t used(net::TypeRarity descriptor) override {
    return reservations[descriptor.type][descriptor.rarity];
  }
};

void extent(ui::CheckboxExtent value) {
  std::cout << std::bit_cast<std::uint32_t>(value.width) << ','
            << std::bit_cast<std::uint32_t>(value.height);
}

void size(ui::CheckboxSizeRange value) {
  extent(value.minimum);
  std::cout << ',';
  extent(value.preferred);
  std::cout << ',';
  extent(value.maximum);
}

}  // namespace

int main() {
  unsigned group_count, frame_count;
  while (std::cin >> group_count >> frame_count) {
    std::vector<std::unique_ptr<ui::InventoryTypeGroup>> groups;
    for (unsigned index = 0, type; index < group_count; ++index) {
      std::cin >> type;
      groups.push_back(std::make_unique<ui::InventoryTypeGroup>(
          static_cast<std::uint8_t>(type)));
    }
    ui::InventoryTypeGridLayout layout;
    for (unsigned frame = 0; frame < frame_count; ++frame) {
      bool invalidate;
      Source source;
      unsigned base_match, entry_count;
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
      const auto& measured = layout.measure(groups, {
        {std::bit_cast<float>(constraints[0]), std::bit_cast<float>(constraints[1])},
        {std::bit_cast<float>(constraints[2]), std::bit_cast<float>(constraints[3])},
      }, source);
      std::cout << "{\"size\":[";
      size(measured.size);
      std::cout << "],\"cells\":[";
      bool first = true;
      for (const auto& cell : measured.cells) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << '[';
        extent(cell.constraints.minimum);
        std::cout << ',';
        extent(cell.constraints.maximum);
        std::cout << ',';
        size(cell.size);
        std::cout << ']';
      }
      std::cout << "],\"rows\":[";
      first = true;
      for (const auto& row : measured.rows) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << '[' << row.first << ',' << row.end << ',';
        extent(row.extent);
        std::cout << ']';
      }
      std::cout << "],\"backdrops\":[";
      first = true;
      for (const auto& group : groups) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << ui::inventory_type_backdrop_visible(group->type, source);
      }
      std::cout << "]}\n";
    }
  }
}

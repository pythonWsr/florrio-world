#include "ui/inventory_rarity_layout.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <string>

using namespace florr::client;

namespace {

class Source final : public ui::InventoryCellSource {
 public:
  bool present{true};
  std::array<ui::InventoryOwnedQuantities, 119> quantities{};
  std::array<ui::InventoryOwnedQuantities, 119> reservations{};
  bool matching{true};
  std::string trace;
  unsigned used_reads{};
  bool reserve_on_second_read{};

  bool matches(net::TypeRarity) override { trace += 'm'; return matching; }
  bool profile_present() override { trace += 'p'; return present; }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    trace += 'o';
    return quantities[descriptor.type][descriptor.rarity];
  }
  std::uint32_t used(net::TypeRarity descriptor) override {
    trace += 'u';
    ++used_reads;
    return reserve_on_second_read && used_reads == 2
        ? quantities[descriptor.type][descriptor.rarity]
        : reservations[descriptor.type][descriptor.rarity];
  }
};

}  // namespace

int main() {
  Source source;
  const std::array<std::uint8_t, 2> order{2, 1};
  source.quantities[2][9] = 1;
  assert(ui::inventory_rarity_header_visible(9, order, source));
  assert(source.trace == "poumpou");
  source.trace.clear();
  source.used_reads = 0;
  source.reserve_on_second_read = true;
  assert(!ui::inventory_rarity_header_visible(9, order, source));
  assert(source.trace == "poumpoupo");
  source.reserve_on_second_read = false;
  source.quantities[2][9] = 0x80000000;
  source.trace.clear();
  assert(!ui::inventory_rarity_header_visible(9, order, source));
  assert(source.trace == "popo");
  source.quantities[2][9] = 1;

  std::array<ui::InventoryRarityGroup, 10> groups;
  for (std::size_t index = 0; index < groups.size(); ++index) {
    auto& group = groups[index];
    group.rarity = static_cast<std::uint8_t>(9 - index);
    for (const auto type : order) {
      group.cells.push_back(std::make_unique<ui::InventoryCellState>(
          ui::InventoryCellState{{type, group.rarity}}));
      source.quantities[type][group.rarity] = 1;
    }
  }
  ui::InventoryRarityStoreLayout layout;
  const auto& measured = layout.measure(groups, order, {{70, 400}, {120, 800}}, source);
  assert(measured.count == 10);
  assert(measured.size.minimum == (ui::CheckboxExtent{70, 1650}));
  assert(measured.size.maximum == (ui::CheckboxExtent{120, 1650}));
  assert(measured.groups[1].constraints.minimum.height == 235);
  assert(measured.groups[3].constraints.minimum.height == 0);
  const auto& first = layout.group_layout(0);
  assert(first.metrics().header.size.minimum == (ui::CheckboxExtent{70, 25}));
  assert(first.metrics().grid.constraints.minimum.height == 375);
  assert(first.grid_metrics().rows.size() == 2);
  const auto trace = source.trace;
  source.present = false;
  assert(&layout.measure({}, {}, {}, source) == &measured);
  assert(source.trace == trace);
  layout.invalidate();
  assert(layout.measure(groups, order, {}, source).size.minimum ==
         (ui::CheckboxExtent{}));

  source.present = true;
  source.quantities[2][9] = 0;
  source.quantities[1][9] = 0;
  source.quantities[3][9] = 1;
  const std::array<std::uint8_t, 3> extended{2, 1, 3};
  layout.invalidate();
  assert(layout.measure(std::span(groups).first(1), extended,
      {{-1, -1}, {10, 0}}, source).size.minimum == (ui::CheckboxExtent{20, 25}));
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  layout.invalidate();
  const auto& nonfinite = layout.measure(std::span(groups).first(1), extended,
      {{nan, nan}, {nan, nan}}, source);
  assert(nonfinite.size.minimum.width == 0);
  assert(nonfinite.size.minimum.height == 25);
  assert(std::isnan(layout.group_layout(0).metrics().header.size.minimum.width));
}

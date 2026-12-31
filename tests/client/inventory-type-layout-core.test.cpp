#include "ui/inventory_type_layout.hpp"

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
  std::array<std::array<bool, 10>, 119> matching{};
  std::string trace;
  unsigned profile_reads{};
  unsigned absent_after{std::numeric_limits<unsigned>::max()};

  bool matches(net::TypeRarity descriptor) override {
    trace += "m" + std::to_string(descriptor.rarity);
    return matching[descriptor.type][descriptor.rarity];
  }
  bool profile_present() override {
    trace += "p";
    return present && profile_reads++ < absent_after;
  }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    trace += "o" + std::to_string(descriptor.rarity);
    return quantities[descriptor.type][descriptor.rarity];
  }
  std::uint32_t used(net::TypeRarity descriptor) override {
    trace += "u" + std::to_string(descriptor.rarity);
    return reservations[descriptor.type][descriptor.rarity];
  }
};

void predicates_and_order() {
  Source source;
  source.quantities[1][0] = 0x80000000;
  source.matching[1][0] = true;
  assert(ui::inventory_type_backdrop_visible(1, source));
  assert(source.trace == "po0m0");
  source.trace.clear();
  assert(!ui::inventory_cell_available({1, 0}, source));
  assert(source.trace == "m0po0");
  source.quantities[1][0] = 1;
  source.reservations[1][0] = 2;
  source.trace.clear();
  assert(ui::inventory_type_backdrop_visible(1, source));
  assert(source.trace == "po0m0");
  assert(!ui::inventory_cell_available({1, 0}, source));

  source.trace.clear();
  const ui::InventoryTypeGroup group{1};
  const auto measured = ui::measure_inventory_type_group(group, source);
  assert(measured.minimum.width == 70 && measured.maximum.height == 70);
  assert(source.trace == "po0m0m0po0u0m1m2m3m4m5m6m7m9m8");

  source = {};
  source.present = false;
  assert(!ui::inventory_type_backdrop_visible(1, source));
  assert(source.trace == std::string(10, 'p'));
  source = {};
  source.quantities[1][9] = 1;
  source.matching[1][9] = true;
  source.absent_after = 1;
  assert(!ui::inventory_type_backdrop_visible(1, source));
  assert(source.trace == "po0ppppppppp");
}

void grid_and_cache() {
  Source source;
  std::vector<std::unique_ptr<ui::InventoryTypeGroup>> groups;
  for (std::uint8_t type = 1; type <= 5; ++type) {
    groups.push_back(std::make_unique<ui::InventoryTypeGroup>(type));
    source.quantities[type][0] = 1;
    source.matching[type][0] = true;
  }
  ui::InventoryTypeGridLayout grid;
  const ui::CheckboxConstraints constraints{{140, 130}, {1, 250}};
  const auto& result = grid.measure(groups, constraints, source);
  assert(grid.valid());
  assert(result.size.minimum == (ui::CheckboxExtent{140, 210}));
  assert(result.rows.size() == 3);
  assert(result.rows[0].first == 0 && result.rows[0].end == 2);
  assert(result.rows[1].first == 2 && result.rows[1].end == 4);
  assert(result.rows[2].first == 4 && result.rows[2].end == 5);
  assert(result.cells[2].constraints.minimum.height == 60);
  assert(result.cells[4].constraints.minimum.height == 0);
  assert(result.cells[4].constraints.maximum.height == 110);
  const auto trace = source.trace;
  source.present = false;
  assert(&grid.measure({}, {}, source) == &result);
  assert(source.trace == trace && grid.metrics().cells.size() == 5);
  grid.invalidate();
  const auto& empty = grid.measure({}, {}, source);
  assert(empty.cells.empty() && empty.rows.empty());
  assert(empty.size.minimum == (ui::CheckboxExtent{}));

  source.present = true;
  source.matching[2][0] = false;
  grid.invalidate();
  const auto& zero_width = grid.measure(groups, {{0, 0}, {1000, 1000}}, source);
  assert(zero_width.rows.size() == 5);
  assert(zero_width.rows[0].end == 1);
  assert(zero_width.rows[1].extent.width == 0);
  assert(zero_width.size.minimum == (ui::CheckboxExtent{70, 280}));
  grid.invalidate();
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto& unbounded = grid.measure(groups, {{nan, nan}, {0, nan}}, source);
  assert(unbounded.rows.size() == 1);
  assert(unbounded.size.minimum == (ui::CheckboxExtent{280, 70}));
  grid.invalidate();
  const auto& nan_height = grid.measure(groups, {{70, nan}, {0, nan}}, source);
  assert(nan_height.rows.size() == 4);
  assert(std::isnan(nan_height.cells[2].constraints.minimum.height));
}

}  // namespace

int main() {
  predicates_and_order();
  grid_and_cache();
}

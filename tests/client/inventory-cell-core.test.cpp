#include "ui/inventory_cell.hpp"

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
  std::array<bool, 10> matching{true, true, true, true, true,
                                true, true, true, true, true};
  std::array<std::uint32_t, 10> quantities{};
  std::array<std::uint32_t, 10> reservations{};
  std::string trace;

  bool matches(net::TypeRarity descriptor) override {
    trace += "m" + std::to_string(descriptor.rarity);
    return matching[descriptor.rarity];
  }
  bool profile_present() override {
    trace += "p";
    return present;
  }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    trace += "o" + std::to_string(descriptor.rarity);
    return quantities[descriptor.rarity];
  }
  std::uint32_t used(net::TypeRarity descriptor) override {
    trace += "u" + std::to_string(descriptor.rarity);
    return reservations[descriptor.rarity];
  }
};

}  // namespace

int main() {
  Source source;
  ui::InventoryCellState cell{{1, 3}, true, 1.0};
  source.matching[3] = false;
  assert(!ui::update_inventory_cell_scale(cell, source, 16).eligible);
  assert(source.trace == "m3" && cell.scale == 1.0);
  source.matching[3] = true;
  source.present = false;
  source.trace.clear();
  assert(!ui::update_inventory_cell_scale(cell, source, 16).eligible);
  assert(source.trace == "m3p" && cell.scale == 1.0);
  source.present = true;
  source.quantities[3] = 0x80000000;
  source.trace.clear();
  assert(!ui::update_inventory_cell_scale(cell, source, 16).eligible);
  assert(source.trace == "m3po3");
  source.quantities[3] = 1;
  source.reservations[3] = 2;
  assert(!ui::update_inventory_cell_scale(cell, source, 16).eligible);
  source.reservations[3] = 0;
  source.quantities[4] = 0x80000000;
  source.quantities[5] = 2;
  source.reservations[5] = 2;
  source.quantities[6] = 1;
  source.matching[6] = false;
  source.quantities[9] = 1;
  source.trace.clear();
  const auto shrinking = ui::update_inventory_cell_scale(cell, source, 16);
  assert(shrinking.eligible && shrinking.higher_available && shrinking.draw_content);
  assert(source.trace == "m3po3u3po4u4po5u5po6u6m6po7u7po8u8po9u9m9");
  assert(cell.scale < 1 && cell.scale > 0.8);
  for (unsigned frame = 0; frame < 300; ++frame)
    (void)ui::update_inventory_cell_scale(cell, source, 16);
  assert(cell.scale >= 0.8 && cell.scale <= 0.8001);
  const auto hidden = ui::update_inventory_cell_scale(cell, source, 16);
  assert(hidden.higher_available && !hidden.draw_content);
  source.matching[3] = false;
  const auto retained = cell.scale;
  assert(!ui::update_inventory_cell_scale(cell, source, 1000).eligible);
  assert(cell.scale == retained);
  source.matching[3] = true;
  source.quantities[9] = 0;
  const auto growing = ui::update_inventory_cell_scale(cell, source, 16);
  assert(!growing.higher_available && growing.draw_content);
  assert(cell.scale > retained);
  cell.stacked = false;
  cell.scale = 0.8;
  source.trace.clear();
  const auto fixed = ui::update_inventory_cell_scale(cell, source, -1);
  assert(fixed.eligible && !fixed.draw_content && cell.scale == 0.8);
  assert(source.trace == "m3po3u3");
  (void)ui::update_inventory_cell_scale(cell, source, 1e-30);
  assert(cell.scale == std::nextafter(0.8, 1.0));
  cell.scale = 0.9;
  assert(ui::update_inventory_cell_scale(
      cell, source, std::numeric_limits<double>::quiet_NaN()).draw_content);
  assert(std::isnan(cell.scale));
}

#pragma once

#include "net/packet_reader.hpp"

#include <cstdint>

namespace florr::client::ui {

struct InventoryCellState {
  net::TypeRarity descriptor;
  bool stacked{};
  double scale{1.0};
};

class InventoryCellSource {
 public:
  virtual ~InventoryCellSource() = default;
  [[nodiscard]] virtual bool matches(net::TypeRarity descriptor) = 0;
  [[nodiscard]] virtual bool profile_present() = 0;
  [[nodiscard]] virtual std::uint32_t owned(net::TypeRarity descriptor) = 0;
  [[nodiscard]] virtual std::uint32_t used(net::TypeRarity descriptor) = 0;
};

struct InventoryCellScaleStep {
  bool eligible{};
  bool higher_available{};
  bool draw_content{};
};

[[nodiscard]] bool inventory_cell_available(
    net::TypeRarity descriptor, InventoryCellSource& source);

// The render prefix only: skipped cells retain their previous scale. Drawing,
// input registration and the later availability reread belong to the caller.
[[nodiscard]] InventoryCellScaleStep update_inventory_cell_scale(
    InventoryCellState& cell, InventoryCellSource& source, double delta_ms);

}  // namespace florr::client::ui

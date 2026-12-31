#pragma once

#include "ui/checkbox.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

namespace florr::client::ui {

struct InventoryGridCell {
  CheckboxConstraints constraints;
  CheckboxSizeRange size;
};

struct InventoryGridRow {
  std::size_t first{};
  std::size_t end{};
  CheckboxExtent extent;
};

struct InventoryGridMetrics {
  CheckboxSizeRange size;
  std::vector<InventoryGridCell> cells;
  std::vector<InventoryGridRow> rows;
};

namespace inventory_layout_detail {

inline float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

template <class Measure>
void measure_grid(InventoryGridMetrics& metrics, std::size_t count,
                  CheckboxConstraints constraints, Measure measure) {
  metrics.size = {};
  metrics.cells.clear();
  metrics.cells.resize(count);
  metrics.rows.clear();
  auto remaining = constraints;
  std::size_t first{};
  while (first < count) {
    float width{}, height{};
    auto end = first;
    while (end < count) {
      auto& cell = metrics.cells[end];
      cell.constraints = remaining;
      cell.size = measure(end);
      const float extent = cell.size.minimum.width;
      const float candidate = width + (end == first ? extent : extent + 0.0f);
      if (end != first && candidate > constraints.minimum.width) break;
      width = candidate;
      height = extent > height ? extent : height;
      ++end;
    }
    metrics.rows.push_back({first, end, {width, height}});
    auto& total = metrics.size.minimum;
    total.width = width > total.width ? width : total.width;
    total.height = total.height + height;
    if (end != count) {
      remaining.minimum.height = nonnegative(remaining.minimum.height - height);
      remaining.maximum.height = nonnegative(remaining.maximum.height - height);
    }
    first = end;
  }
  metrics.size.preferred = metrics.size.minimum;
  metrics.size.maximum = metrics.size.minimum;
}

}  // namespace inventory_layout_detail
}  // namespace florr::client::ui

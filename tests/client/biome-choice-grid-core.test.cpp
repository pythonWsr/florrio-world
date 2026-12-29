#include "ui/biome_choice_grid.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace {
namespace ui = florr::client::ui;

struct Gate {
  std::uint8_t mask{31};
  std::vector<std::uint32_t> calls{};
};

bool allowed(void* context, std::uint32_t option) noexcept {
  auto& gate = *static_cast<Gate*>(context);
  gate.calls.push_back(option);
  return option <= 4 &&
         (option == 0 ? (gate.mask & 31) != 0
                      : (gate.mask & (1u << option)) != 0);
}

ui::BiomeChoiceConstraints constraints(float width = 300.0f,
                                       float height = 200.0f) {
  return {{width, height}, {600.0f, 400.0f}};
}

void bounded_options_and_measurement() {
  auto title = ui::BiomeChoiceOptions::title_choices();
  assert(title.values().size() == 5);
  for (std::size_t index = 0; index < 5; ++index)
    assert(title.values()[index] == index);
  ui::BiomeChoiceOptions maximum;
  for (std::uint32_t index = 0; index < ui::biome_choice_grid_capacity; ++index)
    assert(maximum.append(index));
  assert(!maximum.append(17));
  assert(maximum.values().size() == ui::biome_choice_grid_capacity);

  const auto fixed = ui::measure_biome_choice_cell(constraints(), 90.0f, true);
  assert((fixed.minimum == ui::BiomeChoiceExtent{100.0f, 34.0f}));
  assert(fixed.preferred == fixed.minimum && fixed.maximum == fixed.minimum);
  const auto sentinel = ui::measure_biome_choice_cell(
      {{5.0f, 1.0f}, {20.0f, 2.0f}}, -1.0f, true);
  assert((sentinel.minimum == ui::BiomeChoiceExtent{10.0f, 34.0f}));
  assert((sentinel.maximum == ui::BiomeChoiceExtent{20.0f, 34.0f}));
  const auto hidden = ui::measure_biome_choice_cell(constraints(), 90.0f, false);
  assert(hidden.minimum == ui::BiomeChoiceExtent{});
  assert(hidden.preferred == hidden.minimum && hidden.maximum == hidden.minimum);
}

void wrapping_and_constraints() {
  ui::BiomeChoiceGridCache cache;
  Gate gate;
  const auto options = ui::BiomeChoiceOptions::title_choices();
  const auto& measured =
      cache.measure(options, constraints(), 90.0f, {&gate, allowed});
  assert(cache.valid() && measured.cell_count == 5 && measured.row_count == 2);
  assert((measured.size.minimum == ui::BiomeChoiceExtent{300.0f, 68.0f}));
  assert(measured.size.maximum == measured.size.minimum);
  assert(measured.size.preferred == measured.size.minimum);
  assert(measured.rows[0].first == 0 && measured.rows[0].end == 3);
  assert(measured.rows[1].first == 3 && measured.rows[1].end == 5);
  assert((measured.rows[1].extent == ui::BiomeChoiceExtent{200.0f, 34.0f}));
  assert((gate.calls == std::vector<std::uint32_t>{0, 1, 2, 3, 3, 4}));
  for (std::size_t index = 0; index < measured.cell_count; ++index) {
    const auto& remaining = measured.cells[index].constraints;
    assert(remaining.minimum.width == 300.0f);
    assert(remaining.maximum.width == 600.0f);
    assert(remaining.minimum.height == (index < 3 ? 200.0f : 166.0f));
    assert(remaining.maximum.height == (index < 3 ? 400.0f : 366.0f));
  }

  cache.invalidate();
  gate.calls.clear();
  const auto& narrow = cache.measure(options, constraints(50.0f, 1.0f),
                                     90.0f, {&gate, allowed});
  assert(narrow.row_count == 5);
  assert((narrow.size.minimum == ui::BiomeChoiceExtent{100.0f, 170.0f}));
  assert(gate.calls.size() == 9);
  assert(narrow.cells[1].constraints.minimum.height == 0.0f);
  assert(narrow.cells[4].constraints.minimum.height == 0.0f);

  cache.invalidate();
  const auto below = std::nextafter(300.0f, 0.0f);
  assert(cache.measure(options, constraints(below), 90.0f, {&gate, allowed})
             .rows[0].end == 2);
}

void hidden_cells_and_empty_source() {
  ui::BiomeChoiceGridCache cache;
  Gate gate;
  gate.mask = 8;
  const auto options = ui::BiomeChoiceOptions::title_choices();
  const auto& mixed = cache.measure(options, constraints(100.0f),
                                    90.0f, {&gate, allowed});
  assert(mixed.cell_count == 5 && mixed.row_count == 2);
  assert(mixed.rows[0].first == 0 && mixed.rows[0].end == 3);
  assert(mixed.rows[1].first == 3 && mixed.rows[1].end == 5);
  assert(mixed.cells[1].size.minimum == ui::BiomeChoiceExtent{});
  assert(mixed.cells[2].size.minimum == ui::BiomeChoiceExtent{});
  assert(mixed.cells[4].size.minimum == ui::BiomeChoiceExtent{});

  cache.invalidate();
  gate.mask = 0;
  const auto& hidden = cache.measure(options, constraints(), 90.0f, {&gate, allowed});
  assert(hidden.cell_count == 5 && hidden.row_count == 1);
  assert(hidden.rows[0].first == 0 && hidden.rows[0].end == 5);
  assert(hidden.rows[0].extent == ui::BiomeChoiceExtent{});
  assert(hidden.size.minimum == ui::BiomeChoiceExtent{});

  cache.invalidate();
  gate.calls.clear();
  const auto& empty = cache.measure({}, constraints(), 90.0f, {&gate, allowed});
  assert(empty.cell_count == 0 && empty.row_count == 0);
  assert(empty.size.minimum == ui::BiomeChoiceExtent{});
  assert(gate.calls.empty() && cache.valid());
}

void explicit_cache_and_wrapper() {
  ui::BiomeChoiceGridCache grid;
  ui::BiomeChoiceGroupCache group;
  Gate gate;
  const auto options = ui::BiomeChoiceOptions::title_choices();
  const auto initial = group.measure(grid, options, constraints(1000.0f),
                                     90.0f, {&gate, allowed});
  assert(group.valid() && grid.valid());
  assert((initial.grid_constraints.minimum ==
          ui::BiomeChoiceExtent{300.0f, 190.0f}));
  assert((initial.grid_constraints.maximum ==
          ui::BiomeChoiceExtent{300.0f, 390.0f}));
  assert((initial.size.minimum == ui::BiomeChoiceExtent{310.0f, 98.0f}));
  assert((initial.padded_grid.size.minimum ==
          ui::BiomeChoiceExtent{310.0f, 78.0f}));
  assert(initial.spacer.constraints.minimum.height == 122.0f);
  assert(initial.spacer.constraints.maximum.height == 322.0f);
  assert((initial.spacer.size.minimum == ui::BiomeChoiceExtent{0.0f, 20.0f}));
  const auto calls = gate.calls.size();
  gate.mask = 0;
  assert(group.measure(grid, {}, constraints(1.0f), 1.0f, {&gate, allowed})
             .size.minimum == initial.size.minimum);
  assert(gate.calls.size() == calls);
  group.invalidate();
  const auto stale_grid =
      group.measure(grid, {}, constraints(1.0f), 1.0f, {&gate, allowed});
  assert(stale_grid.padded_grid.size.minimum.height == 78.0f);
  assert(gate.calls.size() == calls);
  grid.invalidate();
  assert(group.measure(grid, {}, constraints(), 90.0f, {&gate, allowed})
             .size.minimum == stale_grid.size.minimum);
  assert(!grid.valid());
  group.invalidate();
  const auto empty =
      group.measure(grid, {}, constraints(), 90.0f, {&gate, allowed});
  assert((empty.size.minimum == ui::BiomeChoiceExtent{10.0f, 30.0f}));
}

void placement_and_button_insets() {
  ui::BiomeChoiceGridCache grid;
  Gate gate;
  const auto options = ui::BiomeChoiceOptions::title_choices();
  const auto& measured =
      grid.measure(options, constraints(), 90.0f, {&gate, allowed});
  const ui::BiomeChoiceGridPlacementInput centered{{10.0f, 20.0f}};
  const auto placed = ui::arrange_biome_choice_grid(measured, centered);
  assert(placed.cell_count == 5);
  assert(placed.cells[0].origin.x == 10.0f);
  assert(placed.cells[1].origin.x == 110.0f);
  assert(placed.cells[2].origin.x == 210.0f);
  assert(placed.cells[3].origin.x == 60.0f);
  assert(placed.cells[3].origin.y == 54.0f);
  assert(placed.cells[4].origin.x == 160.0f);
  assert(placed.cells[4].visible);
  const auto button = ui::arrange_biome_choice_button(
      measured.cells[3], placed.cells[3].origin, 90.0f);
  assert(button.origin.x == 65.0f && button.origin.y == 59.0f);
  assert((button.extent == ui::BiomeChoiceExtent{90.0f, 24.0f}));
  const auto sentinel = ui::arrange_biome_choice_button(
      {{{5.0f, 1.0f}, {20.0f, 2.0f}}, {}}, {}, -1.0f);
  assert(sentinel.extent.width == 0.0f && sentinel.extent.height == 24.0f);

  auto aligned = centered;
  aligned.horizontal = ui::BiomeChoiceAlignment::start;
  assert(ui::arrange_biome_choice_grid(measured, aligned).cells[3].origin.x ==
         10.0f);
  aligned.horizontal = ui::BiomeChoiceAlignment::end;
  assert(ui::arrange_biome_choice_grid(measured, aligned).cells[3].origin.x ==
         110.0f);
}

void culling_is_constrained_unaligned_and_inclusive() {
  ui::BiomeChoiceGridMetrics measured;
  measured.cell_count = 1;
  measured.row_count = 1;
  measured.rows[0] = {0, 1, {100.0f, 34.0f}};
  measured.size.minimum = {100.0f, 34.0f};
  measured.cells[0] = {{{50.0f, 4.0f}, {500.0f, 400.0f}},
                       {{100.0f, 10.0f}, {100.0f, 10.0f}, {100.0f, 10.0f}}};
  ui::BiomeChoiceGridPlacementInput input;
  input.origin = {10.0f, 20.0f};
  input.clip = ui::BiomeChoiceClip{10.0f, 20.0f, 0.0f, 0.0f};
  auto placed = ui::arrange_biome_choice_grid(measured, input);
  assert(placed.cells[0].origin.y == 32.0f);
  assert(placed.cells[0].cull_origin.y == 20.0f);
  assert((placed.cells[0].cull_extent == ui::BiomeChoiceExtent{50.0f, 4.0f}));
  assert(placed.cells[0].visible);

  input.clip = ui::BiomeChoiceClip{60.0f, 24.0f, 0.0f, 0.0f};
  assert(ui::arrange_biome_choice_grid(measured, input).cells[0].visible);
  input.clip->left = std::nextafter(60.0f, 100.0f);
  assert(!ui::arrange_biome_choice_grid(measured, input).cells[0].visible);
  input.clip = ui::BiomeChoiceClip{10.0f, std::nextafter(24.0f, 100.0f),
                                  0.0f, 0.0f};
  assert(!ui::arrange_biome_choice_grid(measured, input).cells[0].visible);

  input.clip = ui::BiomeChoiceClip{10.0f, 20.0f, 0.0f, 0.0f};
  input.vertical = ui::BiomeChoiceAlignment::end;
  placed = ui::arrange_biome_choice_grid(measured, input);
  assert(placed.cells[0].origin.y == 44.0f);
  assert(placed.cells[0].cull_origin.y == 20.0f && placed.cells[0].visible);
}

void floating_point_boundaries() {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const auto sentinel =
      ui::measure_biome_choice_cell({{-0.0f, 0}, {-0.0f, 0}}, -1.0f, true);
  assert(sentinel.minimum.width == 10.0f);
  const auto negative_zero =
      ui::measure_biome_choice_cell(constraints(), -0.0f, true);
  assert(negative_zero.minimum.width == 10.0f);
  const auto unordered =
      ui::measure_biome_choice_cell(constraints(), nan, true);
  assert(std::isnan(unordered.minimum.width));
  ui::BiomeChoiceGridCache grid;
  Gate gate;
  const auto options = ui::BiomeChoiceOptions::title_choices();
  const auto& measured =
      grid.measure(options, constraints(nan), 90.0f, {&gate, allowed});
  assert(measured.row_count == 1 && measured.rows[0].end == 5);
  assert(measured.size.minimum.width == 500.0f);
}

}  // namespace

int main() {
  bounded_options_and_measurement();
  wrapping_and_constraints();
  hidden_cells_and_empty_source();
  explicit_cache_and_wrapper();
  placement_and_button_insets();
  culling_is_constrained_unaligned_and_inclusive();
  floating_point_boundaries();
}

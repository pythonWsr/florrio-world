#include "ui/biome_choice_grid.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
namespace ui = florr::client::ui;

struct Gate {
  std::array<std::uint32_t, ui::biome_choice_grid_capacity> options{};
  std::array<bool, ui::biome_choice_grid_capacity> allowed{};
  std::size_t count{};
};

bool allowed(void* context, std::uint32_t option) noexcept {
  const auto& gate = *static_cast<Gate*>(context);
  for (std::size_t index = 0; index < gate.count; ++index)
    if (gate.options[index] == option) return gate.allowed[index];
  return false;
}

void append(std::vector<std::uint32_t>& result, float value) {
  result.push_back(std::isnan(value) ? 0x7fc00000u
                                   : std::bit_cast<std::uint32_t>(value));
}

void append(std::vector<std::uint32_t>& result, ui::BiomeChoiceExtent value) {
  append(result, value.width);
  append(result, value.height);
}

void append(std::vector<std::uint32_t>& result,
            ui::BiomeChoiceConstraints value) {
  append(result, value.minimum);
  append(result, value.maximum);
}

void append(std::vector<std::uint32_t>& result, ui::BiomeChoiceSizeRange value) {
  append(result, value.minimum);
  append(result, value.preferred);
  append(result, value.maximum);
}

void append(std::vector<std::uint32_t>& result, ui::BiomeChoiceGridCell value) {
  append(result, value.constraints);
  append(result, value.size);
}

}  // namespace

int main() {
  ui::BiomeChoiceGridCache grid;
  ui::BiomeChoiceGroupCache group;
  std::size_t count;
  if (!(std::cin >> count)) return 1;
  for (std::size_t case_index = 0; case_index < count; ++case_index) {
    unsigned mode, invalidate_grid, invalidate_group;
    std::uint32_t shared_bits;
    Gate gate;
    std::cin >> mode >> invalidate_grid >> invalidate_group >> shared_bits
        >> gate.count;
    if (gate.count > ui::biome_choice_grid_capacity) return 2;
    ui::BiomeChoiceOptions options;
    for (std::size_t index = 0; index < gate.count; ++index) {
      unsigned permission;
      std::cin >> gate.options[index] >> permission;
      gate.allowed[index] = permission != 0;
      if (!options.append(gate.options[index])) return 3;
    }
    std::array<std::uint32_t, 4> constraint_bits{};
    for (auto& value : constraint_bits) std::cin >> value;
    const ui::BiomeChoiceConstraints constraints{
        {std::bit_cast<float>(constraint_bits[0]),
         std::bit_cast<float>(constraint_bits[1])},
        {std::bit_cast<float>(constraint_bits[2]),
         std::bit_cast<float>(constraint_bits[3])}};
    const float shared = std::bit_cast<float>(shared_bits);
    if (invalidate_grid) grid.invalidate();
    if (invalidate_group) group.invalidate();
    ui::BiomeChoiceSizeRange returned;
    if (mode == 0)
      returned = grid.measure(options, constraints, shared, {&gate, allowed}).size;
    else
      returned =
          group.measure(grid, options, constraints, shared, {&gate, allowed}).size;

    std::vector<std::uint32_t> result{
        grid.valid(), group.valid(),
        static_cast<std::uint32_t>(grid.metrics().cell_count),
        static_cast<std::uint32_t>(grid.metrics().row_count)};
    append(result, returned);
    const auto& measured = grid.metrics();
    append(result, measured.size);
    for (std::size_t index = 0; index < measured.cell_count; ++index)
      append(result, measured.cells[index]);
    for (std::size_t index = 0; index < measured.row_count; ++index) {
      const auto& row = measured.rows[index];
      result.push_back(static_cast<std::uint32_t>(row.first));
      result.push_back(static_cast<std::uint32_t>(row.end));
      append(result, row.extent);
    }
    append(result, group.metrics().size);
    append(result, group.metrics().padded_grid);
    append(result, group.metrics().spacer);
    std::cout << '[';
    for (std::size_t index = 0; index < result.size(); ++index) {
      if (index) std::cout << ',';
      std::cout << result[index];
    }
    std::cout << "]\n";
  }
}

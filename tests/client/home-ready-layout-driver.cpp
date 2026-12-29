#include "ui/home_ready_layout.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace florr::client::ui;

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

CheckboxConstraints read_constraints() {
  return {{read_float(), read_float()}, {read_float(), read_float()}};
}

CheckboxSizeRange read_range() {
  return {{read_float(), read_float()},
          {read_float(), read_float()},
          {read_float(), read_float()}};
}

void append(std::vector<float>& values, CheckboxExtent value) {
  values.push_back(value.width);
  values.push_back(value.height);
}

void append(std::vector<float>& values, CheckboxConstraints value) {
  append(values, value.minimum);
  append(values, value.maximum);
}

void append(std::vector<float>& values, CheckboxSizeRange value) {
  append(values, value.minimum);
  append(values, value.preferred);
  append(values, value.maximum);
}

struct Child {
  CheckboxSizeRange size;
  bool present{};
};

HomeReadyChildMeasure child(Child& value) {
  return {&value, [](void* context, CheckboxConstraints) noexcept
      -> std::optional<CheckboxSizeRange> {
    const auto& child_value = *static_cast<const Child*>(context);
    return child_value.present ? std::optional(child_value.size) : std::nullopt;
  }};
}

}  // namespace

int main() {
  std::string operation;
  while (std::cin >> operation) {
    const auto constraints = read_constraints();
    const CheckboxTextMetrics nickname{read_float(), read_float(), read_float()};
    const CheckboxExtent toggle{read_float(), read_float()};
    std::vector<float> result;
    if (operation == "primary") {
      const auto metrics = measure_home_ready_primary({
          constraints, nickname, toggle});
      append(result, metrics.size);
      append(result, metrics.nickname);
      append(result, metrics.toggle);
      append(result, metrics.spacer_constraints);
      append(result, metrics.nickname_constraints);
      append(result, metrics.gap_constraints);
      append(result, metrics.toggle_constraints);
    } else {
      assert(operation == "composite");
      unsigned presence{};
      std::cin >> presence;
      std::array<Child, 3> children;
      for (std::size_t index = 0; index < children.size(); ++index) {
        children[index] = {read_range(), (presence & (1u << index)) != 0};
      }
      const auto metrics = measure_home_ready_layout({
          constraints, nickname, toggle,
          child(children[0]), child(children[1]), child(children[2])});
      append(result, metrics.size);
      append(result, metrics.top_spacer_constraints);
      append(result, metrics.primary_constraints);
      append(result, metrics.primary.size);
      append(result, metrics.gap_constraints);
      for (const auto* measured :
           {&metrics.biome, &metrics.locked, &metrics.guest}) {
        append(result, measured->constraints);
        append(result, measured->size);
      }
    }
    for (std::size_t index = 0; index < result.size(); ++index) {
      if (index) std::cout << ' ';
      std::cout << std::bit_cast<std::uint32_t>(result[index]);
    }
    std::cout << '\n';
  }
}

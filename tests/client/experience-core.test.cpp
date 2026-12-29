#include "core/experience.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace {

namespace core = florr::client::core;

void boundaries() {
  core::ExperienceState state;
  std::int64_t threshold{};
  for (std::uint32_t level = 1; level < 200; ++level) {
    const auto cost = core::experience_cost(level);
    assert(cost > 0);
    threshold += cost;
    core::update_experience(state, threshold - 1);
    assert(state.displayed_level == level);
    assert(state.remainder == cost - 1);
    core::update_experience(state, threshold);
    assert(state.displayed_level == level + 1);
    assert(state.remainder == 0);
  }
  core::update_experience(state, std::numeric_limits<std::int64_t>::max());
  assert(state.displayed_level == 200);
  core::update_experience(state, -1);
  assert(state.displayed_level == 1);
  assert(state.remainder == -1);
}

void observe() {
  core::ExperienceState state;
  std::string operation;
  while (std::cin >> operation) {
    if (operation == "reset") {
      std::cin >> state.total >> state.displayed_level >> state.remainder;
    } else {
      assert(operation == "update");
      std::int64_t total{};
      std::cin >> total;
      core::update_experience(state, total);
    }
    assert(std::cin);
    std::cout << state.total << ' ' << state.displayed_level << ' '
              << state.remainder << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
    return 0;
  }
  boundaries();
}

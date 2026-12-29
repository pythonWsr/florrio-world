#include "ui/row_transition.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

namespace {

using florr::client::ui::RowTransition;
using florr::client::ui::RowTransitionTiming;

void initial_update_and_order() {
  for (const auto timing : {RowTransitionTiming::title_status,
                            RowTransitionTiming::title_prompt}) {
    RowTransition opened;
    opened.update(true, std::numeric_limits<double>::quiet_NaN(), timing);
    assert(opened.initialized && opened.layout == 1 && opened.visual == 1);
    RowTransition closed;
    closed.update(false, 1000, timing);
    assert(closed.initialized && closed.layout == 0 && closed.visual == 0);
    closed.update(true, 16, timing);
    assert(closed.layout > 0 && closed.visual == 0);
    closed.layout = 1;
    closed.update(true, 16, timing);
    assert(closed.layout == 1 && closed.visual > 0);
    opened.update(false, 16, timing);
    assert(opened.layout == 1 && opened.visual < 1);
    opened.visual = 0;
    opened.update(false, 16, timing);
    assert(opened.layout < 1 && opened.visual == 0);
  }
}

void rates_and_zero_elapsed() {
  RowTransition status{0, 0, true}, prompt = status;
  status.update(true, 16);
  prompt.update(true, 16, RowTransitionTiming::title_prompt);
  assert(status.layout > prompt.layout);
  status = {0.5f, 0.25f, true};
  status.update(true, -1);
  assert(status.layout == 0.5f && status.visual == 0.25f);
  status.update(false, 0);
  assert(status.layout == 0.5f && status.visual == 0.25f);
  status.update(true, std::numeric_limits<double>::infinity());
  assert(status.layout == 1 && status.visual == 0.25f);
  status.update(true, std::numeric_limits<double>::infinity());
  assert(status.layout == 1 && status.visual == 1);
}

void observe() {
  unsigned timing{}, initialized{}, visible{};
  std::uint32_t layout_bits{}, visual_bits{};
  std::uint64_t delta_bits{};
  while (std::cin >> timing >> initialized >> visible >> std::hex >>
         layout_bits >> visual_bits >> delta_bits >> std::dec) {
    RowTransition state{std::bit_cast<float>(layout_bits),
                        std::bit_cast<float>(visual_bits),
                        initialized != 0};
    state.update(visible != 0, std::bit_cast<double>(delta_bits),
                 timing ? RowTransitionTiming::title_prompt
                        : RowTransitionTiming::title_status);
    std::cout << std::hex << std::setfill('0')
              << std::setw(8) << std::bit_cast<std::uint32_t>(state.layout) << ' '
              << std::setw(8) << std::bit_cast<std::uint32_t>(state.visual)
              << std::dec << ' ' << state.initialized << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
    return 0;
  }
  initial_update_and_order();
  rates_and_zero_elapsed();
}

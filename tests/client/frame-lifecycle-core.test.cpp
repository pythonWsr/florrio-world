#include "core/frame_lifecycle.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>

using florr::client::core::FrameHooks;
using florr::client::core::FrameLifecycle;
using florr::client::core::FrameStatus;
using florr::client::core::FrameTiming;
using florr::client::core::MainLoopInstaller;
using florr::client::core::frame_timing;

namespace {

struct Observed {
  FrameLifecycle lifecycle;
  std::array<unsigned, 16> events{};
  std::size_t count{};
  double previous{};
  FrameTiming timing{};
  bool check_reentry{};

  void record(unsigned event, const FrameTiming& frame) noexcept {
    assert(lifecycle.in_frame());
    assert(lifecycle.previous_sample_ms() == previous);
    assert(frame.sample_ms == timing.sample_ms);
    assert(frame.elapsed_ms == timing.elapsed_ms);
    assert(frame.render_elapsed_ms == timing.render_elapsed_ms);
    events[count++] = event;
    if (check_reentry) {
      assert(lifecycle.frame(frame.sample_ms, hooks()) == FrameStatus::reentrant);
      assert(!lifecycle.seed(frame.sample_ms));
    }
  }

  FrameHooks hooks() noexcept {
    return {this,
        [](void* context, const FrameTiming& timing) noexcept {
          static_cast<Observed*>(context)->record(1, timing);
        },
        [](void* context, const FrameTiming& timing) noexcept {
          static_cast<Observed*>(context)->record(2, timing);
        },
        [](void* context, const FrameTiming& timing) noexcept {
          static_cast<Observed*>(context)->record(3, timing);
        },
        [](void* context, const FrameTiming& timing) noexcept {
          static_cast<Observed*>(context)->record(4, timing);
        }};
  }

  MainLoopInstaller installer() noexcept {
    return {this, [](void* context) noexcept {
      auto& observed = *static_cast<Observed*>(context);
      assert(!observed.lifecycle.in_frame());
      assert(observed.lifecycle.scheduled());
      assert(observed.lifecycle.previous_sample_ms() ==
             observed.timing.sample_ms);
      observed.events[observed.count++] = 5;
    }};
  }
};

void timing_precision() {
  auto timing = frame_timing(100.125, 75.0);
  assert(timing.sample_ms == 100.125 && timing.elapsed_ms == 25.125 &&
         timing.render_elapsed_ms == 25.125f);
  timing = frame_timing(12.0, 13.0);
  assert(timing.elapsed_ms == 0.0 && !std::signbit(timing.elapsed_ms));
  timing = frame_timing(-0.0, 0.0);
  assert(timing.elapsed_ms == 0.0 && !std::signbit(timing.elapsed_ms));
  timing = frame_timing(16777217.0, 0.0);
  assert(timing.elapsed_ms == 16777217.0 &&
         timing.render_elapsed_ms == 16777216.0f);
  timing = frame_timing(3600000.0, 0.0);
  assert(timing.elapsed_ms == 3600000.0);
  timing = frame_timing(std::numeric_limits<double>::quiet_NaN(), 0.0);
  assert(std::isnan(timing.elapsed_ms) &&
         std::isnan(timing.render_elapsed_ms));
}

void frame_order_and_commit() {
  Observed observed;
  assert(observed.lifecycle.frame(10.0, observed.hooks()) ==
         FrameStatus::uninitialized);
  assert(observed.count == 0);
  observed.previous = 10.0;
  observed.timing = frame_timing(26.5, 10.0);
  observed.check_reentry = true;
  assert(observed.lifecycle.seed(observed.previous));
  assert(observed.lifecycle.frame(26.5, observed.hooks()) ==
         FrameStatus::completed);
  assert(observed.count == 4);
  assert((observed.events == std::array<unsigned, 16>{1, 2, 3, 4}));
  assert(observed.lifecycle.previous_sample_ms() == 26.5);

  observed.previous = 26.5;
  observed.timing = frame_timing(24.0, 26.5);
  assert(observed.lifecycle.frame(24.0, observed.hooks()) ==
         FrameStatus::completed);
  assert(observed.lifecycle.previous_sample_ms() == 24.0);
  observed.previous = 24.0;
  observed.timing = frame_timing(30.0, 24.0);
  assert(observed.lifecycle.frame(30.0, observed.hooks()) ==
         FrameStatus::completed);
  assert(observed.lifecycle.previous_sample_ms() == 30.0);
}

void missing_stages_do_not_advance_clock() {
  Observed observed;
  assert(observed.lifecycle.seed(10.0));
  for (unsigned stage = 0; stage < 4; ++stage) {
    auto hooks = observed.hooks();
    switch (stage) {
      case 0: hooks.update_surface = nullptr; break;
      case 1: hooks.dispatch_input = nullptr; break;
      case 2: hooks.render = nullptr; break;
      case 3: hooks.flush = nullptr; break;
    }
    assert(observed.lifecycle.frame(20.0, hooks) == FrameStatus::missing_hook);
    assert(observed.lifecycle.previous_sample_ms() == 10.0);
    assert(observed.count == 0 && !observed.lifecycle.in_frame());
  }
}

void initial_frame_precedes_scheduling() {
  Observed observed;
  observed.previous = 100.0;
  observed.timing = frame_timing(125.0, 100.0);
  assert(observed.lifecycle.start(100.0, 125.0, observed.hooks(), {}) ==
         FrameStatus::missing_hook);
  assert(!observed.lifecycle.initialized() && !observed.lifecycle.scheduled());
  assert(observed.lifecycle.start(100.0, 125.0, observed.hooks(),
                                  observed.installer()) ==
         FrameStatus::completed);
  assert(observed.count == 5);
  assert((observed.events == std::array<unsigned, 16>{1, 2, 3, 4, 5}));
  assert(!observed.lifecycle.seed(130.0));
  assert(observed.lifecycle.start(100.0, 125.0, observed.hooks(),
                                  observed.installer()) ==
         FrameStatus::already_scheduled);
  assert(observed.count == 5);
}

void input_edges_are_finished_after_flush() {
  Observed observed;
  observed.previous = 10.0;
  observed.timing = frame_timing(26.0, 10.0);
  auto hooks = observed.hooks();
  hooks.finish_input = [](void* context, const FrameTiming& timing) noexcept {
    auto& state = *static_cast<Observed*>(context);
    assert(state.count == 4);
    state.record(6, timing);
  };
  assert(observed.lifecycle.seed(observed.previous));
  assert(observed.lifecycle.frame(26.0, hooks) == FrameStatus::completed);
  assert(observed.count == 5);
  assert((observed.events == std::array<unsigned, 16>{1, 2, 3, 4, 6}));
  assert(observed.lifecycle.previous_sample_ms() == 26.0);
}

}  // namespace

int main() {
  timing_precision();
  frame_order_and_commit();
  missing_stages_do_not_advance_clock();
  initial_frame_precedes_scheduling();
  input_edges_are_finished_after_flush();
}

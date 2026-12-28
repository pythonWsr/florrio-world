#include "core/clock.hpp"

#include <array>
#include <cassert>
#include <cstddef>

using florr::client::core::ClientClock;
using florr::client::core::ClockSource;
using florr::client::core::ClockState;

namespace {

struct Source {
  bool available{};
  std::array<double, 8> values{};
  std::size_t probes{};
  std::size_t reads{};

  ClockSource source() noexcept {
    return {this,
        [](void* context) noexcept {
          auto& source = *static_cast<Source*>(context);
          ++source.probes;
          return source.available;
        },
        [](void* context, bool preferred) noexcept {
          auto& source = *static_cast<Source*>(context);
          assert(source.reads < source.values.size());
          assert(preferred == source.available);
          return source.values[source.reads++];
        }};
  }
};

void lazy_sampling_and_state() {
  Source source{.available = true, .values = {100.0, 200.0, 300.0}};
  ClientClock clock({}, source.source());
  assert(clock.now() == 200.0);
  assert(source.probes == 1 && source.reads == 2);
  const auto state = clock.state();
  assert(state.source_initialized && state.source_available &&
         state.initial_sample_initialized && state.initial_sample == 100.0 &&
         !state.use_cached_sample);
  assert(clock.now() == 300.0);
  assert(source.probes == 1 && source.reads == 3);
}

void cached_sampling_and_reset() {
  Source source{.available = true, .values = {11.0, 22.0}};
  ClientClock clock(
      {.source_initialized = true,
       .source_available = false,
       .initial_sample_initialized = true,
       .initial_sample = 7.0,
       .use_cached_sample = true,
       .cached_sample = 99.0},
      source.source());
  assert(clock.now() == 99.0);
  assert(source.probes == 0 && source.reads == 0);
  clock.reset();
  assert(clock.now() == 22.0);
  assert(source.probes == 1 && source.reads == 2);
}

void scalar_clock_bridge() {
  Source source{.available = false, .values = {3.0, 4.0}};
  ClientClock clock({}, source.source());
  const auto scalar = clock.scalar_clock();
  assert(scalar.now() == 4.0);
  assert(source.probes == 1 && source.reads == 2);
}

}  // namespace

int main() {
  lazy_sampling_and_state();
  cached_sampling_and_reset();
  scalar_clock_bridge();
}

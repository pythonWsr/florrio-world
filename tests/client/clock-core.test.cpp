#include "core/clock.hpp"

#include <array>
#include <cassert>
#include <cstddef>

using florr::client::core::ClientClock;
using florr::client::core::ClockSource;
using florr::client::core::ClockState;
using florr::client::core::CachedClockSample;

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

void scoped_cache_restores_only_cache_fields() {
  Source source{.available = false, .values = {10.0, 20.0, 30.0}};
  ClientClock clock({}, source.source());
  {
    const CachedClockSample outer(clock, 100.0);
    assert(clock.now() == 100.0);
    assert(source.probes == 1 && source.reads == 1);
    assert(clock.state().initial_sample == 10.0);
    {
      const CachedClockSample inner(clock, 200.0);
      assert(clock.scalar_clock().now() == 200.0);
      assert(source.reads == 1);
    }
    assert(clock.now() == 100.0);
    assert(clock.state().cached_sample == 100.0);
  }
  const auto state = clock.state();
  assert(state.initial_sample_initialized && state.initial_sample == 10.0);
  assert(state.source_initialized && !state.source_available);
  assert(!state.use_cached_sample && state.cached_sample == 0.0);
  assert(clock.now() == 20.0);
  assert(source.probes == 1 && source.reads == 2);
}

void scoped_cache_preserves_an_existing_sample() {
  Source source{};
  ClientClock clock(
      {.source_initialized = true,
       .initial_sample_initialized = true,
       .initial_sample = 7.0,
       .use_cached_sample = true,
       .cached_sample = 42.0},
      source.source());
  {
    const CachedClockSample scope(clock, 99.0);
    assert(clock.now() == 99.0);
  }
  assert(clock.now() == 42.0);
  assert(clock.state().initial_sample == 7.0);
  assert(source.probes == 0 && source.reads == 0);
}

}  // namespace

int main() {
  lazy_sampling_and_state();
  cached_sampling_and_reset();
  scalar_clock_bridge();
  scoped_cache_restores_only_cache_fields();
  scoped_cache_preserves_an_existing_sample();
}

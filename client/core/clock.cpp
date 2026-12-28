#include "core/clock.hpp"

namespace florr::client::core {

void ClientClock::initialize_source() const noexcept {
  if (state_.source_initialized) return;
  if (!source_.probe) __builtin_trap();
  state_.source_available = source_.probe(source_.context);
  state_.source_initialized = true;
}

double ClientClock::sample() const noexcept {
  if (!source_.sample) __builtin_trap();
  initialize_source();
  return source_.sample(source_.context, state_.source_available);
}

double ClientClock::now() const noexcept {
  if (!state_.initial_sample_initialized) {
    state_.initial_sample = sample();
    state_.initial_sample_initialized = true;
  }

  return state_.use_cached_sample ? state_.cached_sample : sample();
}

ScalarClock ClientClock::scalar_clock() noexcept {
  return {this, [](void* context) noexcept {
            return static_cast<ClientClock*>(context)->now();
          }};
}

}  // namespace florr::client::core

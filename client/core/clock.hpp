#pragma once

#include "core/scalar_animation.hpp"

#include <cstdint>

namespace florr::client::core {

struct ClockSource {
  void* context;
  bool (*probe)(void* context) noexcept;
  double (*sample)(void* context, bool preferred) noexcept;
};

struct ClockState {
  bool source_initialized{};
  bool source_available{};
  bool initial_sample_initialized{};
  double initial_sample{};
  bool use_cached_sample{};
  double cached_sample{};
};

class ClientClock {
 public:
  ClientClock(ClockState state, ClockSource source) noexcept
      : state_(state), source_(source) {}

  // Initialize the source once, then return the cached or host sample.
  double now() const noexcept;
  ScalarClock scalar_clock() noexcept;
  ClockState state() const noexcept { return state_; }
  void reset(ClockState state = {}) noexcept { state_ = state; }

 private:
  friend class CachedClockSample;

  void initialize_source() const noexcept;
  double sample() const noexcept;

  mutable ClockState state_;
  ClockSource source_;
};

class CachedClockSample {
 public:
  CachedClockSample(ClientClock& clock, double sample) noexcept
      : clock_(clock),
        previous_cached_(clock.state_.use_cached_sample),
        previous_sample_(clock.state_.cached_sample) {
    clock_.state_.cached_sample = sample;
    clock_.state_.use_cached_sample = true;
  }
  ~CachedClockSample() {
    clock_.state_.use_cached_sample = previous_cached_;
    clock_.state_.cached_sample = previous_sample_;
  }
  CachedClockSample(const CachedClockSample&) = delete;
  CachedClockSample& operator=(const CachedClockSample&) = delete;

 private:
  ClientClock& clock_;
  bool previous_cached_;
  double previous_sample_;
};

}  // namespace florr::client::core

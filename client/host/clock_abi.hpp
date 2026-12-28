#pragma once

#include "core/clock.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

// These addresses are supplied by the caller that owns the Wasm state. The
// semantic clock never knows where its state is stored.
struct ClockStateAddresses {
  std::uint32_t source_initialized;
  std::uint32_t source_available;
  std::uint32_t initial_sample_initialized;
  std::uint32_t initial_sample;
  std::uint32_t use_cached_sample;
  std::uint32_t cached_sample;
};

struct ClockHost {
  void* context;
  bool (*probe)(void* context) noexcept;
  double (*sample)(void* context, bool preferred) noexcept;
};

core::ClockState read_clock_state(core::LinearMemory memory,
                                  ClockStateAddresses addresses) noexcept;
void write_clock_state(core::LinearMemory memory, ClockStateAddresses addresses,
                       core::ClockState state) noexcept;

class ClientClockAbi {
 public:
  ClientClockAbi(core::LinearMemory memory, ClockStateAddresses addresses,
                 ClockHost host) noexcept
      : memory_(memory), addresses_(addresses), host_(host) {}

  double now() const noexcept;
  core::ScalarClock scalar_clock() noexcept;

 private:
  core::LinearMemory memory_;
  ClockStateAddresses addresses_;
  mutable ClockHost host_;
};

}  // namespace florr::client::host

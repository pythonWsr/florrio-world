#pragma once

#include "core/linear_memory.hpp"
#include "core/scalar_animation.hpp"

#include <cstdint>

namespace florr::client::core {

struct ClockImports {
  void* context;
  std::uint32_t (*invoke_integer)(void* context, std::uint32_t code,
                                  std::uint32_t signature,
                                  std::uint32_t arguments) noexcept;  // f0, a.a
  double (*invoke_double)(void* context, std::uint32_t code,
                          std::uint32_t signature,
                          std::uint32_t arguments) noexcept;  // f2, a.c
};

struct ClockAddresses {
  std::uint32_t source_available = 4648912;
  std::uint32_t source_initialized = 4648913;
  std::uint32_t initial_sample = 4648920;
  std::uint32_t initial_sample_initialized = 4648928;
  std::uint32_t cached_sample = 6236048;
  std::uint32_t use_cached_sample = 6236056;
  std::uint32_t source_probe = 4614215;
  std::uint32_t probe_signature = 303300;
  std::uint32_t preferred_source = 4614279;
  std::uint32_t fallback_source = 4614309;
  std::uint32_t sample_signature = 4601969;
};

class ClientClock {
 public:
  ClientClock(LinearMemory memory, ClockImports imports,
              std::uint32_t& stack_pointer, ClockAddresses addresses = {}) noexcept
      : memory_(memory), imports_(imports), stack_pointer_(stack_pointer),
        addresses_(addresses) {}

  // f375: initialize the source once, then return the cached or host sample.
  double now() const noexcept;
  ScalarClock scalar_clock() noexcept;

 private:
  std::uint32_t select_source(std::uint32_t frame,
                              std::uint32_t offset) const noexcept;
  double sample(std::uint32_t source_available) const noexcept;

  LinearMemory memory_;
  ClockImports imports_;
  std::uint32_t& stack_pointer_;
  ClockAddresses addresses_;
};

}  // namespace florr::client::core

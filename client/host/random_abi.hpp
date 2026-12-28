#pragma once

#include "host/linear_memory.hpp"
#include "core/random.hpp"

#include <cstdint>

namespace florr::client::host {

struct RandomStateAddresses {
  std::uint32_t device_initialized;
  std::uint32_t engine_state;
  std::uint32_t engine_initialized;
};

struct EntropyHost {
  void* context;
  int (*fill)(void* context, std::uint32_t destination,
              std::uint32_t length) noexcept;
  void (*fail)(void* context) noexcept;
};

core::RandomState read_random_state(core::LinearMemory memory,
                                    RandomStateAddresses addresses) noexcept;
void write_random_state(core::LinearMemory memory, RandomStateAddresses addresses,
                         core::RandomState state) noexcept;

std::uint32_t random_device_word(core::LinearMemory memory,
                                 std::uint32_t output_buffer,
                                 EntropyHost host) noexcept;
std::uint32_t random_integer(core::LinearMemory memory, std::uint32_t state_address,
                             std::uint32_t minimum, std::uint32_t maximum) noexcept;

class ClientRandomAbi {
 public:
  ClientRandomAbi(core::LinearMemory memory, RandomStateAddresses addresses,
                   core::RandomDeviceHooks device) noexcept
      : memory_(memory), addresses_(addresses), device_(device) {}

  float uniform_float(float minimum, float maximum) const noexcept;
  std::uint32_t uniform_integer(std::uint32_t minimum,
                                std::uint32_t maximum) const noexcept;

 private:
  core::LinearMemory memory_;
  RandomStateAddresses addresses_;
  core::RandomDeviceHooks device_;
};

}  // namespace florr::client::host

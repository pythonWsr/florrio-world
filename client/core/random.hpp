#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>
#include <string_view>

namespace florr::client::core {

inline constexpr std::string_view random_device_token = "/dev/urandom";

struct RandomStateAddresses {
  std::uint32_t device_initialized;
  std::uint32_t engine_state;
  std::uint32_t engine_initialized;
};

inline constexpr RandomStateAddresses original_random_state{
    5221881, 5221884, 5221888};

struct RandomDeviceHooks {
  void* context;
  // Native string validation/construction and destructor registration: f611/f626.
  void (*prepare)(void* context, std::string_view token) noexcept;
  std::uint32_t (*word)(void* context) noexcept;
};

struct EntropyHost {
  void* context;
  // Import a.Ga / f86: fill the supplied linear-memory range; zero is success.
  int (*fill)(void* context, std::uint32_t destination, std::uint32_t length) noexcept;
  void (*fail)(void* context) noexcept;
};

// f586: the caller supplies its native 16-byte stack frame.
std::uint32_t random_device_word(LinearMemory memory, std::uint32_t stack_frame,
                                 EntropyHost host) noexcept;

// Inlined minstd_rand step shared by f425/f988.
std::uint32_t advance_random_state(std::uint32_t state) noexcept;

// f988: inclusive range sampling with rejection; only the final state is stored.
std::uint32_t random_integer(LinearMemory memory, std::uint32_t state_address,
                             std::uint32_t minimum, std::uint32_t maximum) noexcept;

class ClientRandom {
 public:
  ClientRandom(LinearMemory memory, RandomStateAddresses addresses,
               RandomDeviceHooks device) noexcept
      : memory_(memory), addresses_(addresses), device_(device) {}

  // f425 / f511: both routes lazily initialize the same engine.
  float uniform_float(float minimum, float maximum) const noexcept;
  std::uint32_t uniform_integer(std::uint32_t minimum,
                                std::uint32_t maximum) const noexcept;

 private:
  std::uint32_t seed() const noexcept;

  LinearMemory memory_;
  RandomStateAddresses addresses_;
  RandomDeviceHooks device_;
};

}  // namespace florr::client::core

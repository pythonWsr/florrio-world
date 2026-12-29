#pragma once

#include <cstdint>
#include <random>
#include <string_view>

namespace florr::client::core {

inline constexpr std::string_view random_device_token = "/dev/urandom";

struct RandomDeviceHooks {
  void* context;
  // Native string validation/construction and destructor registration: f611/f626.
  void (*prepare)(void* context, std::string_view token) noexcept;
  std::uint32_t (*word)(void* context) noexcept;
};

struct RandomState {
  bool device_initialized{};
  // Once initialized, minstd_rand state is in [1, 2147483646].
  std::uint32_t engine_state{1};
  bool engine_initialized{};
};

// Invalid seeds (zero or a multiple of 2147483647) follow minstd_rand's
// normalization to state 1; this prevents the old zero-state rejection loop.
std::uint32_t advance_random_state(std::uint32_t state) noexcept;

// Inclusive spans wrap in uint32_t, including reversed bounds. Equal bounds do
// not consume the engine; a full-width span returns an unshifted 32-bit sample.
std::uint32_t random_integer(std::uint32_t& state, std::uint32_t minimum,
                             std::uint32_t maximum) noexcept;

class ClientRandom {
 public:
  explicit ClientRandom(RandomDeviceHooks device) noexcept;
  ClientRandom(RandomState state, RandomDeviceHooks device) noexcept;

  // All distributions lazily initialize and consume the same owned engine.
  float uniform_float(float minimum, float maximum) const noexcept;
  double uniform_double(double minimum, double maximum) const noexcept;
  std::uint32_t uniform_integer(std::uint32_t minimum,
                                std::uint32_t maximum) const noexcept;
  RandomState state() const noexcept { return state_; }
  void reset(RandomState state = {}) noexcept;

 private:
  void initialize_engine() const noexcept;

  mutable std::minstd_rand engine_;
  mutable RandomState state_;
  RandomDeviceHooks device_;
};

}  // namespace florr::client::core

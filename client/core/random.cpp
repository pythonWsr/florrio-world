#include "core/random.hpp"

#include <limits>

namespace florr::client::core {
namespace {

std::uint32_t normalized_seed(std::uint32_t seed) noexcept {
  const auto state = seed % std::minstd_rand::modulus;
  return state ? static_cast<std::uint32_t>(state) : 1;
}

class ObservedEngine {
 public:
  using result_type = std::minstd_rand::result_type;

  ObservedEngine(std::minstd_rand& engine, std::uint32_t& state) noexcept
      : engine_(engine), state_(state) {}

  static constexpr result_type min() noexcept { return std::minstd_rand::min(); }
  static constexpr result_type max() noexcept { return std::minstd_rand::max(); }

  result_type operator()() noexcept {
    const auto value = engine_();
    state_ = static_cast<std::uint32_t>(value);
    return value;
  }

 private:
  std::minstd_rand& engine_;
  std::uint32_t& state_;
};

std::uint32_t sample_integer(ObservedEngine& engine, std::uint32_t minimum,
                             std::uint32_t maximum) noexcept {
  if (minimum == maximum) return maximum;
  const std::uint32_t span = maximum - minimum + 1;
  const auto limit = span ? span - 1 : std::numeric_limits<std::uint32_t>::max();
  const auto sample = std::uniform_int_distribution<std::uint32_t>(0, limit)(engine);
  return span ? minimum + sample : sample;
}

}  // namespace

std::uint32_t advance_random_state(std::uint32_t state) noexcept {
  return static_cast<std::uint32_t>(std::minstd_rand(state)());
}

std::uint32_t random_integer(std::uint32_t& state,
                             std::uint32_t minimum, std::uint32_t maximum) noexcept {
  std::minstd_rand engine(state);
  ObservedEngine observed(engine, state);
  return sample_integer(observed, minimum, maximum);
}

ClientRandom::ClientRandom(RandomDeviceHooks device) noexcept
    : ClientRandom({}, device) {}

ClientRandom::ClientRandom(RandomState state, RandomDeviceHooks device) noexcept
    : engine_(state.engine_state), state_(state), device_(device) {
  if (state_.engine_initialized) state_.engine_state = normalized_seed(state.engine_state);
}

void ClientRandom::reset(RandomState state) noexcept {
  engine_.seed(state.engine_state);
  state_ = state;
  if (state_.engine_initialized) state_.engine_state = normalized_seed(state.engine_state);
}

void ClientRandom::initialize_engine() const noexcept {
  if (state_.engine_initialized) return;
  if (!state_.device_initialized) {
    if (!device_.prepare) __builtin_trap();
    device_.prepare(device_.context, random_device_token);
    state_.device_initialized = true;
  }
  if (!device_.word) __builtin_trap();
  const auto word = device_.word(device_.context);
  engine_.seed(word);
  state_.engine_state = normalized_seed(word);
  state_.engine_initialized = true;
}

float ClientRandom::uniform_float(float minimum, float maximum) const noexcept {
  initialize_engine();
  ObservedEngine observed(engine_, state_.engine_state);
  const float extent = maximum - minimum;
  const float unit = std::generate_canonical<float, std::numeric_limits<float>::digits>(observed);
  return extent * unit + minimum;
}

double ClientRandom::uniform_double(double minimum, double maximum) const noexcept {
  initialize_engine();
  ObservedEngine observed(engine_, state_.engine_state);
  const double extent = maximum - minimum;
  const double unit =
      std::generate_canonical<double, std::numeric_limits<double>::digits>(observed);
  return extent * unit + minimum;
}

std::uint32_t ClientRandom::uniform_integer(std::uint32_t minimum,
                                           std::uint32_t maximum) const noexcept {
  initialize_engine();
  ObservedEngine observed(engine_, state_.engine_state);
  return sample_integer(observed, minimum, maximum);
}

}  // namespace florr::client::core

#include "core/random.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <string_view>

using florr::client::core::ClientRandom;
using florr::client::core::RandomDeviceHooks;
using florr::client::core::RandomState;
using florr::client::core::advance_random_state;
using florr::client::core::random_device_token;
using florr::client::core::random_integer;

namespace {

constexpr auto maximum_word = std::numeric_limits<std::uint32_t>::max();
constexpr auto modulus = static_cast<std::uint32_t>(std::minstd_rand::modulus);

struct Device {
  std::array<std::uint32_t, 8> words{};
  std::size_t prepares{};
  std::size_t reads{};

  RandomDeviceHooks hooks() noexcept {
    return {this,
        [](void* context, std::string_view token) noexcept {
          auto& device = *static_cast<Device*>(context);
          assert(token == random_device_token);
          ++device.prepares;
        },
        [](void* context) noexcept {
          auto& device = *static_cast<Device*>(context);
          assert(device.reads < device.words.size());
          return device.words[device.reads++];
        }};
  }
};

struct ReferenceEngine {
  using result_type = std::minstd_rand::result_type;
  std::minstd_rand engine;
  std::uint32_t state;
  std::size_t calls{};

  explicit ReferenceEngine(std::uint32_t seed) : engine(seed), state(seed) {}
  static constexpr result_type min() { return std::minstd_rand::min(); }
  static constexpr result_type max() { return std::minstd_rand::max(); }
  result_type operator()() {
    const auto value = engine();
    state = static_cast<std::uint32_t>(value);
    ++calls;
    return value;
  }
};

std::uint32_t reference_integer(ReferenceEngine& engine, std::uint32_t minimum,
                                std::uint32_t maximum) {
  if (minimum == maximum) return maximum;
  const std::uint32_t span = maximum - minimum + 1;
  const auto sample =
      std::uniform_int_distribution<std::uint32_t>(0, span ? span - 1 : maximum_word)(engine);
  return span ? minimum + sample : sample;
}

void expect_state(RandomState state, bool device, std::uint32_t engine,
                   bool initialized) {
  assert(state.device_initialized == device && state.engine_state == engine &&
      state.engine_initialized == initialized);
}

void standard_engine_and_fixed_samples() {
  constexpr std::array<std::uint32_t, 10> sequence{
      48271, 182605794, 1291394886, 1914720637, 2078669041,
      407355683, 1105902161, 854716505, 564586691, 1596680831};
  std::uint32_t state = 1;
  for (const auto expected : sequence) {
    state = advance_random_state(state);
    assert(state == expected);
  }
  assert(advance_random_state(0) == sequence.front());
  assert(advance_random_state(modulus) == sequence.front());
  assert(advance_random_state(maximum_word) == sequence.front());
  assert(advance_random_state(modulus - 1) == 2147435376u);

  struct Sample {
    std::uint32_t minimum;
    std::uint32_t maximum;
    std::uint32_t result;
    std::uint32_t state;
  };
  constexpr std::array samples{
      Sample{0, 0, 0, 1},
      Sample{0, 1, 0, 48271},
      Sample{0, 2, 2, 48271},
      Sample{10, 19, 11, 182605794},
      Sample{0, maximum_word, 3163445217u, 182605794},
      Sample{5, 4, 3163445217u, 182605794},
      Sample{0x80000000u, 0x7fffffffu, 3163445217u, 182605794},
      Sample{0xfffffff8u, 6, 6, 48271}};
  for (const auto& sample : samples) {
    state = 1;
    assert(random_integer(state, sample.minimum, sample.maximum) == sample.result);
    assert(state == sample.state);
  }
  state = 0;
  assert(random_integer(state, 37, 37) == 37 && state == 0);
  assert(random_integer(state, 0, 1) == 0 && state == 48271);
}

void inclusive_and_wrapping_spans() {
  struct Range {
    std::uint32_t minimum;
    std::uint32_t maximum;
  };
  constexpr std::array ranges{
      Range{0, 0}, Range{37, 37}, Range{0, 1}, Range{0, 2}, Range{0, 3},
      Range{0, 0xffffu}, Range{0, 0x10000u}, Range{0, 0x3fffffffu},
      Range{0, 0x40000000u}, Range{0, 0x7fffffffu}, Range{0, 0x80000000u},
      Range{0, maximum_word}, Range{10, 19}, Range{maximum_word - 3, maximum_word},
      Range{0x7ffffffbu, 0x80000005u}, Range{0xfffffff8u, 6},
      Range{5, 4}, Range{0x80000000u, 0x7fffffffu}, Range{10, 8}};
  for (const auto seed : {1u, 2u, 42u, modulus - 1, 0u, modulus, maximum_word}) {
    for (const auto range : ranges) {
      ReferenceEngine expected(seed);
      auto state = seed;
      for (std::size_t index = 0; index < 64; ++index) {
        const auto value = random_integer(state, range.minimum, range.maximum);
        assert(value == reference_integer(expected, range.minimum, range.maximum));
        assert(state == expected.state);
        const std::uint32_t span = range.maximum - range.minimum + 1;
        if (span) assert(value - range.minimum < span);
      }
    }
  }
}

void lazy_owned_lifecycle() {
  Device device;
  device.words = {modulus, 42, maximum_word};
  ClientRandom random(device.hooks());
  expect_state(random.state(), false, 1, false);
  assert(device.prepares == 0 && device.reads == 0);
  assert(random.uniform_integer(7, 7) == 7);
  expect_state(random.state(), true, 1, true);
  assert(device.prepares == 1 && device.reads == 1);
  assert(random.uniform_float(0.0f, 1.0f) == static_cast<float>(48270) * 0x1p-31f);
  expect_state(random.state(), true, 48271, true);
  auto expected_state = std::uint32_t{48271};
  const auto expected_integer = random_integer(expected_state, 10, 19);
  assert(random.uniform_integer(10, 19) == expected_integer);
  expect_state(random.state(), true, expected_state, true);
  assert(device.prepares == 1 && device.reads == 1);

  random.reset({true, 999, false});
  assert(random.uniform_integer(9, 9) == 9);
  expect_state(random.state(), true, 42, true);
  assert(device.prepares == 1 && device.reads == 2);
  random.reset();
  expect_state(random.state(), false, 1, false);
  assert(random.uniform_integer(9, 9) == 9);
  expect_state(random.state(), true, 1, true);
  assert(device.prepares == 2 && device.reads == 3);

  ClientRandom restored({false, 42, true}, {});
  assert(restored.uniform_integer(7, 7) == 7);
  expect_state(restored.state(), false, 42, true);
  restored.reset({true, modulus, true});
  expect_state(restored.state(), true, 1, true);
  assert(restored.uniform_integer(7, 7) == 7);
  expect_state(restored.state(), true, 1, true);
}

void floating_samples_and_copying() {
  const auto same_bits = [](float first, float second) {
    return std::bit_cast<std::uint32_t>(first) == std::bit_cast<std::uint32_t>(second);
  };
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto infinity = std::numeric_limits<float>::infinity();
  constexpr std::array<std::array<float, 2>, 5> finite_bounds{{
      {0.0f, 1.0f}, {-10.0f, 13.0f}, {5.0f, -8.0f},
      {7.0f, 7.0f}, {-0.0f, -0.0f}}};
  for (const auto seed : {1u, 42u, modulus - 1}) {
    ClientRandom random({true, seed, true}, {});
    std::minstd_rand expected(seed);
    for (const auto bounds : finite_bounds) {
      const auto state = static_cast<std::uint32_t>(expected());
      const float unit = static_cast<float>(state - 1) * 0x1p-31f;
      const float value = (bounds[1] - bounds[0]) * unit + bounds[0];
      assert(same_bits(random.uniform_float(bounds[0], bounds[1]), value));
      expect_state(random.state(), true, state, true);
    }
  }
  for (const auto bounds : {std::array{0.0f, infinity},
           std::array{-infinity, infinity}, std::array{nan, 1.0f}}) {
    ClientRandom random({true, 42, true}, {});
    const auto state = advance_random_state(42);
    const float unit = static_cast<float>(state - 1) * 0x1p-31f;
    const float expected = (bounds[1] - bounds[0]) * unit + bounds[0];
    const auto value = random.uniform_float(bounds[0], bounds[1]);
    assert(std::isnan(expected) ? std::isnan(value) : same_bits(value, expected));
    expect_state(random.state(), true, state, true);
  }

  ClientRandom original({true, 42, true}, {});
  original.uniform_integer(0, 99);
  auto copied = original;
  for (std::size_t index = 0; index < 16; ++index) {
    assert(original.uniform_integer(0, maximum_word) ==
        copied.uniform_integer(0, maximum_word));
    assert(original.state().engine_state == copied.state().engine_state);
  }
}

void double_sampling_and_shared_engine() {
  const auto same_bits = [](double first, double second) {
    return std::bit_cast<std::uint64_t>(first) ==
        std::bit_cast<std::uint64_t>(second);
  };
  constexpr std::array<std::array<double, 2>, 6> bounds{{
      {0.0, 1.0}, {-10.0, 13.0}, {5.0, -8.0},
      {7.0, 7.0}, {-0.0, -0.0}, {0.0, 1190.0 * maximum_word}}};
  for (const auto seed : {1u, 42u, modulus - 1, 0u, modulus, maximum_word}) {
    ClientRandom random({true, seed, true}, {});
    ReferenceEngine expected(seed);
    for (const auto range : bounds) {
      const auto calls = expected.calls;
      const auto unit =
          std::generate_canonical<double, std::numeric_limits<double>::digits>(expected);
      const double value = (range[1] - range[0]) * unit + range[0];
      assert(same_bits(random.uniform_double(range[0], range[1]), value));
      assert(expected.calls - calls == 2);
      expect_state(random.state(), true, expected.state, true);
      assert(random.uniform_integer(1, 119) == reference_integer(expected, 1, 119));
      const auto float_unit =
          std::generate_canonical<float, std::numeric_limits<float>::digits>(expected);
      assert(random.uniform_float(0.0f, 1.0f) == float_unit);
      expect_state(random.state(), true, expected.state, true);
    }
    auto copied = random;
    for (std::size_t index = 0; index < 16; ++index) {
      assert(same_bits(random.uniform_double(0.0, 1.0),
          copied.uniform_double(0.0, 1.0)));
      assert(random.state().engine_state == copied.state().engine_state);
    }
  }

  Device device;
  device.words = {42, 1};
  ClientRandom random(device.hooks());
  ReferenceEngine expected(42);
  const auto unit =
      std::generate_canonical<double, std::numeric_limits<double>::digits>(expected);
  assert(same_bits(random.uniform_double(0.0, 1.0), unit));
  expect_state(random.state(), true, expected.state, true);
  assert(device.prepares == 1 && device.reads == 1);
  random.reset({true, 1, false});
  assert(random.uniform_double(9.0, 9.0) == 9.0);
  assert(device.prepares == 1 && device.reads == 2);
  assert(random.state().engine_state == 182605794);

  const auto nan = std::numeric_limits<double>::quiet_NaN();
  const auto infinity = std::numeric_limits<double>::infinity();
  for (const auto range : {std::array{0.0, infinity},
           std::array{-infinity, infinity}, std::array{nan, 1.0}}) {
    ClientRandom sample({true, 42, true}, {});
    ReferenceEngine reference(42);
    const auto canonical =
        std::generate_canonical<double, std::numeric_limits<double>::digits>(reference);
    const double value = (range[1] - range[0]) * canonical + range[0];
    const double actual = sample.uniform_double(range[0], range[1]);
    assert(std::isnan(value) ? std::isnan(actual) : same_bits(actual, value));
    expect_state(sample.state(), true, reference.state, true);
  }
}

}  // namespace

int main() {
  standard_engine_and_fixed_samples();
  inclusive_and_wrapping_spans();
  lazy_owned_lifecycle();
  floating_samples_and_copying();
  double_sampling_and_shared_engine();
}

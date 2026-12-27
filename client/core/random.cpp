#include "core/random.hpp"

#include <bit>

namespace florr::client::core {
namespace {

constexpr std::uint32_t modulus = 2147483647;
constexpr std::uint32_t engine_range = modulus - 1;

std::uint32_t low_mask(std::uint32_t bits) noexcept {
  return bits ? 0xffffffffu >> (32 - bits) : 0;
}

std::uint32_t accepted_word(std::uint32_t& state, std::uint32_t limit) noexcept {
  std::uint32_t result;
  do {
    state = advance_random_state(state);
    result = state - 1;
  } while (result >= limit);
  return result;
}

struct BitSamplingPlan {
  std::uint32_t chunks;
  std::uint32_t chunk_bits;
  std::uint32_t limit;
  std::uint32_t small_chunks;
  std::uint32_t small_mask;
  std::uint32_t large_mask;
  std::uint32_t large_limit;
};

BitSamplingPlan bit_sampling_plan(std::uint32_t bits) noexcept {
  std::uint32_t chunks = (bits + 29) / 30;
  std::uint32_t chunk_bits = bits / chunks;
  std::uint32_t limit = (0xffffffffu << chunk_bits) & engine_range;
  if ((engine_range ^ limit) > limit / chunks) {
    ++chunks;
    chunk_bits = bits / chunks;
    limit = (0xffffffffu << chunk_bits) & engine_range;
  }

  return {chunks, chunk_bits, limit, chunks - bits % chunks,
          low_mask(chunk_bits), low_mask(chunk_bits + 1),
          (0xfffffffeu << chunk_bits) & engine_range};
}

std::uint32_t independent_bits(std::uint32_t& state,
                               const BitSamplingPlan& plan) noexcept {
  std::uint32_t result = 0;
  for (std::uint32_t index = 0; index < plan.small_chunks; ++index) {
    const auto word = accepted_word(state, plan.limit);
    result = (result << plan.chunk_bits) + (word & plan.small_mask);
  }
  for (std::uint32_t index = plan.small_chunks; index < plan.chunks; ++index) {
    const auto word = accepted_word(state, plan.large_limit);
    result = (result << (plan.chunk_bits + 1)) + (word & plan.large_mask);
  }
  return result;
}

}  // namespace

std::uint32_t random_device_word(LinearMemory memory, std::uint32_t stack_frame,
                                 EntropyHost host) noexcept {
  if (host.fill(host.context, stack_frame + 12, 4)) {
    host.fail(host.context);
    __builtin_trap();
  }
  return memory.load<std::uint32_t>(stack_frame, 12);
}

std::uint32_t advance_random_state(std::uint32_t state) noexcept {
  const auto quotient = state / 44488;
  const auto low_product = (state - quotient * 44488) * 48271;
  const auto high_product = quotient * 3399;
  return low_product - high_product + (low_product < high_product ? modulus : 0);
}

std::uint32_t random_integer(LinearMemory memory, std::uint32_t state_address,
                             std::uint32_t minimum, std::uint32_t maximum) noexcept {
  if (minimum == maximum) return maximum;
  const auto range = maximum - minimum + 1;
  auto state = memory.load<std::uint32_t>(state_address);
  if (!range) {
    const auto high = accepted_word(state, 2147418112);
    const auto low = accepted_word(state, 2147418112);
    memory.store<std::uint32_t>(state_address, 0, state);
    return (high << 16) | (low & 65535);
  }
  const auto bits = static_cast<std::uint32_t>(std::bit_width(range - 1));
  const auto plan = bit_sampling_plan(bits);
  std::uint32_t result;
  do {
    result = independent_bits(state, plan);
  } while (result >= range);
  memory.store<std::uint32_t>(state_address, 0, state);
  return minimum + result;
}

std::uint32_t ClientRandom::seed() const noexcept {
  if (!memory_.load<std::uint8_t>(addresses_.device_initialized)) {
    device_.prepare(device_.context, random_device_token);
    memory_.store<std::uint8_t>(addresses_.device_initialized, 0, 1);
  }
  const auto word = device_.word(device_.context);
  memory_.store<std::uint8_t>(addresses_.engine_initialized, 0, 1);
  const auto value = word % modulus;
  return value ? value : 1;
}

float ClientRandom::uniform_float(float minimum, float maximum) const noexcept {
  const auto initial = memory_.load<std::uint8_t>(addresses_.engine_initialized)
      ? memory_.load<std::uint32_t>(addresses_.engine_state)
      : seed();
  const auto state = advance_random_state(initial);
  memory_.store<std::uint32_t>(addresses_.engine_state, 0, state);
  const float extent = maximum - minimum;
  const float unit = static_cast<float>(state - 1) * 0x1p-31f;
  return extent * unit + minimum;
}

std::uint32_t ClientRandom::uniform_integer(std::uint32_t minimum,
                                           std::uint32_t maximum) const noexcept {
  if (!memory_.load<std::uint8_t>(addresses_.engine_initialized))
    memory_.store<std::uint32_t>(addresses_.engine_state, 0, seed());
  return random_integer(memory_, addresses_.engine_state, minimum, maximum);
}

}  // namespace florr::client::core

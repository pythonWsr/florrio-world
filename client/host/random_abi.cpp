#include "host/random_abi.hpp"

namespace florr::client::host {
namespace {

void write_flag(core::LinearMemory memory, std::uint32_t address,
                 bool value) noexcept {
  memory.store<std::uint8_t>(address, 0, value ? std::uint8_t{1} : std::uint8_t{0});
}

}  // namespace

core::RandomState read_random_state(core::LinearMemory memory,
                                    RandomStateAddresses addresses) noexcept {
  return {memory.load<std::uint8_t>(addresses.device_initialized) != 0,
      memory.load<std::uint32_t>(addresses.engine_state),
      memory.load<std::uint8_t>(addresses.engine_initialized) != 0};
}

void write_random_state(core::LinearMemory memory, RandomStateAddresses addresses,
                         core::RandomState state) noexcept {
  write_flag(memory, addresses.device_initialized, state.device_initialized);
  memory.store<std::uint32_t>(addresses.engine_state, 0, state.engine_state);
  write_flag(memory, addresses.engine_initialized, state.engine_initialized);
}

std::uint32_t random_device_word(core::LinearMemory memory,
                                 std::uint32_t output_buffer,
                                 EntropyHost host) noexcept {
  constexpr std::uint32_t word_bytes = sizeof(std::uint32_t);
  memory.region(output_buffer, word_bytes);
  if (host.fill(host.context, output_buffer, word_bytes)) {
    host.fail(host.context);
    __builtin_trap();
  }
  return memory.load<std::uint32_t>(output_buffer);
}

std::uint32_t random_integer(core::LinearMemory memory, std::uint32_t state_address,
                             std::uint32_t minimum, std::uint32_t maximum) noexcept {
  auto state = memory.load<std::uint32_t>(state_address);
  const auto result = core::random_integer(state, minimum, maximum);
  if (minimum != maximum) memory.store<std::uint32_t>(state_address, 0, state);
  return result;
}

float ClientRandomAbi::uniform_float(float minimum, float maximum) const noexcept {
  core::ClientRandom random(read_random_state(memory_, addresses_), device_);
  const auto result = random.uniform_float(minimum, maximum);
  write_random_state(memory_, addresses_, random.state());
  return result;
}

std::uint32_t ClientRandomAbi::uniform_integer(
    std::uint32_t minimum, std::uint32_t maximum) const noexcept {
  core::ClientRandom random(read_random_state(memory_, addresses_), device_);
  const auto result = random.uniform_integer(minimum, maximum);
  write_random_state(memory_, addresses_, random.state());
  return result;
}

}  // namespace florr::client::host

#include "host/random_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

using florr::client::core::LinearMemory;
using florr::client::core::RandomDeviceHooks;
namespace host = florr::client::host;

namespace {

struct Device {
  std::size_t prepares{};
  std::size_t reads{};

  RandomDeviceHooks hooks() noexcept {
    return {this,
        [](void* context, std::string_view token) noexcept {
          auto& device = *static_cast<Device*>(context);
          assert(token == "/dev/urandom");
          ++device.prepares;
        },
        [](void* context) noexcept {
          auto& device = *static_cast<Device*>(context);
          ++device.reads;
          return std::uint32_t{42};
        }};
  }
};

void state_boundary_and_reuse() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  LinearMemory memory(bytes);
  constexpr host::RandomStateAddresses addresses{35, 81, 119};
  memory.store<std::uint8_t>(addresses.device_initialized, 0, 0x7f);
  memory.store<std::uint32_t>(addresses.engine_state, 0, 42);
  memory.store<std::uint8_t>(addresses.engine_initialized, 0, 0x80);
  const auto before = bytes;
  auto state = host::read_random_state(memory, addresses);
  assert(state.device_initialized && state.engine_state == 42 &&
      state.engine_initialized && bytes == before);
  host::write_random_state(memory, addresses, state);
  auto expected_bytes = before;
  LinearMemory expected(expected_bytes);
  expected.store<std::uint8_t>(addresses.device_initialized, 0, 1);
  expected.store<std::uint32_t>(addresses.engine_state, 0, 42);
  expected.store<std::uint8_t>(addresses.engine_initialized, 0, 1);
  assert(bytes == expected_bytes);
  state = {false, 1, false};
  host::write_random_state(memory, addresses, state);
  expected.store<std::uint8_t>(addresses.device_initialized, 0, 0);
  expected.store<std::uint32_t>(addresses.engine_state, 0, 1);
  expected.store<std::uint8_t>(addresses.engine_initialized, 0, 0);
  assert(bytes == expected_bytes);

  Device device;
  host::ClientRandomAbi random(memory, addresses, device.hooks());
  assert(random.uniform_integer(7, 7) == 7);
  expected.store<std::uint8_t>(addresses.device_initialized, 0, 1);
  expected.store<std::uint32_t>(addresses.engine_state, 0, 42);
  expected.store<std::uint8_t>(addresses.engine_initialized, 0, 1);
  assert(bytes == expected_bytes && device.prepares == 1 && device.reads == 1);
  memory.store<std::uint8_t>(addresses.device_initialized, 0, 0x7f);
  memory.store<std::uint8_t>(addresses.engine_initialized, 0, 0x80);
  expected.store<std::uint8_t>(addresses.device_initialized, 0, 0x7f);
  expected.store<std::uint8_t>(addresses.engine_initialized, 0, 0x80);
  florr::client::core::ClientRandom reference({true, 42, true}, {});
  assert(random.uniform_float(-3.0f, 5.0f) == reference.uniform_float(-3.0f, 5.0f));
  expected.store<std::uint8_t>(addresses.device_initialized, 0, 1);
  expected.store<std::uint8_t>(addresses.engine_initialized, 0, 1);
  expected.store<std::uint32_t>(
      addresses.engine_state, 0, reference.state().engine_state);
  assert(bytes == expected_bytes && device.prepares == 1 && device.reads == 1);
  assert(random.uniform_integer(10, 19) == reference.uniform_integer(10, 19));
  expected.store<std::uint32_t>(
      addresses.engine_state, 0, reference.state().engine_state);
  assert(bytes == expected_bytes && device.prepares == 1 && device.reads == 1);

  constexpr std::uint32_t second_state = 151;
  memory.store<std::uint32_t>(second_state, 0, 1);
  expected.store<std::uint32_t>(second_state, 0, 182605794);
  assert(host::random_integer(memory, second_state, 5, 4) == 3163445217u);
  assert(bytes == expected_bytes);
  const auto unchanged = bytes;
  assert(host::random_integer(memory, second_state, 33, 33) == 33);
  assert(bytes == unchanged);
}

void entropy_output_buffer() {
  std::array<std::byte, 128> bytes;
  bytes.fill(std::byte{0x5a});
  LinearMemory memory(bytes);
  struct Entropy {
    LinearMemory memory;
    std::uint32_t expected_destination;
    std::size_t fills{};
    std::size_t failures{};
  } entropy{memory, 61};
  const host::EntropyHost host_hooks{
      &entropy,
      [](void* context, std::uint32_t destination,
          std::uint32_t length) noexcept {
        auto& entropy = *static_cast<Entropy*>(context);
        assert(destination == entropy.expected_destination && length == 4);
        ++entropy.fills;
        entropy.memory.store<std::uint32_t>(destination, 0, 0x12345678u);
        return 0;
      },
      [](void* context) noexcept {
        ++static_cast<Entropy*>(context)->failures;
      }};
  auto expected_bytes = bytes;
  LinearMemory expected(expected_bytes);
  expected.store<std::uint32_t>(entropy.expected_destination, 0, 0x12345678u);
  assert(host::random_device_word(memory, entropy.expected_destination, host_hooks) ==
      0x12345678u);
  assert(entropy.fills == 1 && entropy.failures == 0 && bytes == expected_bytes);
}

}  // namespace

int main() {
  state_boundary_and_reuse();
  entropy_output_buffer();
}

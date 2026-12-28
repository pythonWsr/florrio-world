#include "host/clock_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::LinearMemory;
using florr::client::host::ClockHost;
using florr::client::host::ClockStateAddresses;
using florr::client::host::ClientClockAbi;
namespace host = florr::client::host;

namespace {

struct Source {
  bool available{};
  std::array<double, 8> values{};
  std::size_t probes{};
  std::size_t reads{};

  ClockHost hooks() noexcept {
    return {this,
        [](void* context) noexcept {
          auto& source = *static_cast<Source*>(context);
          ++source.probes;
          return source.available;
        },
        [](void* context, bool preferred) noexcept {
          auto& source = *static_cast<Source*>(context);
          assert(preferred == source.available);
          return source.values[source.reads++];
        }};
  }
};

void state_round_trip_and_sampling() {
  std::array<std::byte, 256> bytes;
  bytes.fill(std::byte{0xa5});
  LinearMemory memory(bytes);
  constexpr ClockStateAddresses addresses{35, 36, 37, 48, 56, 64};
  memory.store<std::uint8_t>(addresses.source_initialized, 0, 0);
  memory.store<std::uint8_t>(addresses.source_available, 0, 0);
  memory.store<std::uint8_t>(addresses.initial_sample_initialized, 0, 0);
  memory.store<double>(addresses.initial_sample, 0, 0.0);
  memory.store<std::uint8_t>(addresses.use_cached_sample, 0, 0);
  memory.store<double>(addresses.cached_sample, 0, 0.0);

  Source source{.available = true, .values = {10.0, 20.0, 30.0}};
  ClientClockAbi clock(memory, addresses, source.hooks());
  assert(clock.now() == 20.0);
  assert(source.probes == 1 && source.reads == 2);
  auto state = host::read_clock_state(memory, addresses);
  assert(state.source_initialized && state.source_available &&
         state.initial_sample_initialized && state.initial_sample == 10.0);
  assert(clock.now() == 30.0);
  assert(source.probes == 1 && source.reads == 3);
}

void cached_state_avoids_host_calls() {
  std::array<std::byte, 128> bytes;
  bytes.fill(std::byte{0});
  LinearMemory memory(bytes);
  constexpr ClockStateAddresses addresses{1, 2, 3, 16, 24, 32};
  host::write_clock_state(memory, addresses,
                          {.source_initialized = true,
                           .source_available = false,
                           .initial_sample_initialized = true,
                           .initial_sample = 5.0,
                           .use_cached_sample = true,
                           .cached_sample = 77.0});
  Source source{.available = true, .values = {1.0, 2.0}};
  ClientClockAbi clock(memory, addresses, source.hooks());
  assert(clock.now() == 77.0);
  assert(source.probes == 0 && source.reads == 0);
}

}  // namespace

int main() {
  state_round_trip_and_sampling();
  cached_state_avoids_host_calls();
}

#include "host/clock_abi.hpp"

namespace florr::client::host {
namespace {

bool probe(void* context) noexcept {
  const auto& host = *static_cast<const ClockHost*>(context);
  if (!host.probe) __builtin_trap();
  return host.probe(host.context);
}

double sample(void* context, bool preferred) noexcept {
  const auto& host = *static_cast<const ClockHost*>(context);
  if (!host.sample) __builtin_trap();
  return host.sample(host.context, preferred);
}

}  // namespace

core::ClockState read_clock_state(core::LinearMemory memory,
                                  ClockStateAddresses addresses) noexcept {
  return {
      .source_initialized =
          memory.load<std::uint8_t>(addresses.source_initialized) != 0,
      .source_available =
          memory.load<std::uint8_t>(addresses.source_available) != 0,
      .initial_sample_initialized =
          memory.load<std::uint8_t>(addresses.initial_sample_initialized) != 0,
      .initial_sample = memory.load<double>(addresses.initial_sample),
      .use_cached_sample =
          memory.load<std::uint8_t>(addresses.use_cached_sample) != 0,
      .cached_sample = memory.load<double>(addresses.cached_sample),
  };
}

void write_clock_state(core::LinearMemory memory, ClockStateAddresses addresses,
                       core::ClockState state) noexcept {
  memory.store<std::uint8_t>(addresses.source_initialized, 0,
                             state.source_initialized ? std::uint8_t{1}
                                                       : std::uint8_t{0});
  memory.store<std::uint8_t>(addresses.source_available, 0,
                             state.source_available ? std::uint8_t{1}
                                                    : std::uint8_t{0});
  memory.store<std::uint8_t>(addresses.initial_sample_initialized, 0,
                             state.initial_sample_initialized ? std::uint8_t{1}
                                                              : std::uint8_t{0});
  memory.store<double>(addresses.initial_sample, 0, state.initial_sample);
  memory.store<std::uint8_t>(addresses.use_cached_sample, 0,
                             state.use_cached_sample ? std::uint8_t{1}
                                                     : std::uint8_t{0});
  memory.store<double>(addresses.cached_sample, 0, state.cached_sample);
}

double ClientClockAbi::now() const noexcept {
  const auto state = read_clock_state(memory_, addresses_);
  const core::ClockSource source{&host_, probe, sample};
  core::ClientClock clock(state, source);
  const auto value = clock.now();
  write_clock_state(memory_, addresses_, clock.state());
  return value;
}

core::ScalarClock ClientClockAbi::scalar_clock() noexcept {
  return {this, [](void* context) noexcept {
            return static_cast<ClientClockAbi*>(context)->now();
          }};
}

}  // namespace florr::client::host

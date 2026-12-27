#include "core/clock.hpp"

namespace florr::client::core {

std::uint32_t ClientClock::select_source(std::uint32_t frame,
                                         std::uint32_t offset) const noexcept {
  if (memory_.load<std::uint8_t>(addresses_.source_initialized) == 0) {
    memory_.store<std::uint32_t>(frame, offset, 0);
    const auto result = imports_.invoke_integer(
        imports_.context, addresses_.source_probe,
        addresses_.probe_signature, frame + offset);
    memory_.store<std::uint8_t>(addresses_.source_initialized, 0, 1);
    const auto available = static_cast<std::uint32_t>(result != 0);
    memory_.store<std::uint8_t>(
        addresses_.source_available, 0, static_cast<std::uint8_t>(available));
    return available;
  }
  return memory_.load<std::uint8_t>(addresses_.source_available);
}

double ClientClock::sample(std::uint32_t source_available) const noexcept {
  const auto code = source_available != 0
                        ? addresses_.preferred_source
                        : addresses_.fallback_source;
  return imports_.invoke_double(
      imports_.context, code, addresses_.sample_signature, 0);
}

double ClientClock::now() const noexcept {
  const auto frame = stack_pointer_ - 32;
  stack_pointer_ = frame;
  if (memory_.load<std::uint8_t>(addresses_.initial_sample_initialized) == 0) {
    const auto value = sample(select_source(frame, 16));
    memory_.store<std::uint8_t>(addresses_.initial_sample_initialized, 0, 1);
    memory_.store<double>(addresses_.initial_sample, 0, value);
  }

  double value;
  if (memory_.load<std::uint8_t>(addresses_.use_cached_sample) != 0) {
    value = memory_.load<double>(addresses_.cached_sample);
  } else {
    value = sample(select_source(frame, 0));
  }
  stack_pointer_ = frame + 32;
  return value;
}

ScalarClock ClientClock::scalar_clock() noexcept {
  return {this, [](void* context) noexcept {
            return static_cast<ClientClock*>(context)->now();
          }};
}

}  // namespace florr::client::core

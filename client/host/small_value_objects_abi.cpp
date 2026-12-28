#include "host/small_value_objects_abi.hpp"

#include <type_traits>

namespace florr::client::host {
namespace {

std::uint32_t allocation_size(core::SmallValueKind kind) noexcept {
  switch (kind) {
    case core::SmallValueKind::stateless:
      return 8;
    case core::SmallValueKind::scalar_accumulator:
      return 24;
    case core::SmallValueKind::scalar_phase:
      return 32;
  }
  __builtin_trap();
}

}  // namespace

core::SmallValueDescriptor read_small_value_descriptor(
    core::LinearMemory memory, std::uint32_t source) noexcept {
  const auto tag = memory.load<std::uint8_t>(source, 2);
  return {memory.load<std::uint16_t>(source), tag};
}

void write_small_value_object(
    core::LinearMemory memory, std::uint32_t destination,
    const core::SmallValueObject& value) noexcept {
  const auto& descriptor = core::small_value_descriptor(value);
  memory.store<std::uint8_t>(destination, 6, descriptor.tag);
  memory.store<std::uint16_t>(destination, 4, descriptor.discriminator);
  std::visit(
      [&](const auto& state) noexcept {
        using State = std::decay_t<decltype(state)>;
        if constexpr (std::is_same_v<State, core::StatelessValueObject>) {
          memory.store<std::uint32_t>(destination, 0, 4432928u);
        } else {
          memory.store<double>(destination, 16, state.accumulated_delta);
          memory.store<float>(destination, 8, state.scalar);
          if constexpr (
              std::is_same_v<State, core::ScalarAccumulatorValueObject>) {
            memory.store<std::uint32_t>(destination, 0, 4432576u);
          } else {
            memory.store<std::uint32_t>(destination, 0, 4432704u);
            memory.store<double>(destination, 24, state.phase);
          }
        }
      },
      value);
}

std::uint32_t construct_small_value_object(
    core::LinearMemory memory, std::uint32_t source, core::SmallValueKind kind,
    const core::AllocationImport& allocation) noexcept {
  const auto destination =
      core::allocate_or_abort(allocation_size(kind), allocation);
  const auto descriptor = read_small_value_descriptor(memory, source);
  write_small_value_object(
      memory, destination, core::make_small_value_object(kind, descriptor));
  return destination;
}

}  // namespace florr::client::host

namespace florr::client::core {

std::uint32_t construct_24_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  return host::construct_small_value_object(
      memory, source, SmallValueKind::scalar_accumulator, allocation);
}

std::uint32_t construct_8_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  return host::construct_small_value_object(
      memory, source, SmallValueKind::stateless, allocation);
}

std::uint32_t construct_32_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  return host::construct_small_value_object(
      memory, source, SmallValueKind::scalar_phase, allocation);
}

}  // namespace florr::client::core

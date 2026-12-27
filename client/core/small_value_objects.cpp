#include "core/small_value_objects.hpp"

namespace florr::client::core {
namespace {

std::uint32_t allocate_with_header(LinearMemory memory, std::uint32_t source,
                                   std::uint32_t bytes, std::uint32_t vtable,
                                   const AllocationImport& allocation) noexcept {
  const auto object = allocate_or_abort(bytes, allocation);
  memory.store<std::uint8_t>(object, 6, memory.load<std::uint8_t>(source, 2));
  memory.store<std::uint16_t>(object, 4, memory.load<std::uint16_t>(source));
  memory.store<std::uint32_t>(object, 0, vtable);
  return object;
}

}  // namespace

std::uint32_t construct_24_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  const auto object = allocate_with_header(memory, source, 24, 4432576u, allocation);
  memory.store<std::uint64_t>(object, 16, 0);
  memory.store<std::uint32_t>(object, 8, 0);
  return object;
}

std::uint32_t construct_8_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  return allocate_with_header(memory, source, 8, 4432928u, allocation);
}

std::uint32_t construct_32_byte_value(
    LinearMemory memory, std::uint32_t source,
    const AllocationImport& allocation) noexcept {
  const auto object = allocate_with_header(memory, source, 32, 4432704u, allocation);
  memory.store<std::uint64_t>(object, 16, 0);
  memory.store<std::uint32_t>(object, 8, 0);
  memory.store<std::uint64_t>(object, 24, 0);
  return object;
}

}  // namespace florr::client::core

#include "core/runtime_helpers.hpp"

namespace florr::client::core {

void release_allocation(std::uint32_t address,
                        const ReleaseImport& imports) noexcept {
  imports.release(imports.context, address);
}

std::uint32_t allocate_or_abort(std::uint32_t bytes,
                                const AllocationImport& imports) noexcept {
  const auto allocation = imports.allocate(imports.context, bytes != 0 ? bytes : 1u);
  if (allocation != 0) return allocation;
  imports.abort(imports.context);
  __builtin_unreachable();
}

std::uint32_t identity(std::uint32_t value) noexcept {
  return value;
}

std::uint32_t zero(std::uint32_t) noexcept {
  return 0;
}

std::uint32_t one(std::uint32_t) noexcept {
  return 1;
}

void noop(std::uint32_t, std::uint32_t, std::uint32_t) noexcept {}

}  // namespace florr::client::core

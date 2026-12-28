#include "host/runtime_helpers_abi.hpp"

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
  __builtin_trap();
}

}  // namespace florr::client::core

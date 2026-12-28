#pragma once

#include <cstdint>

namespace florr::client::core {

// Legacy ownership entry points. Semantic clients use Emscripten's allocator;
// recovered ABI callers supply their allocation and release operations.
struct ReleaseImport {
  void* context;
  void (*release)(void* context, std::uint32_t address) noexcept;
};

struct AllocationImport {
  void* context;
  std::uint32_t (*allocate)(void* context, std::uint32_t bytes) noexcept;
  void (*abort)(void* context) noexcept;
};

void release_allocation(std::uint32_t address,
                        const ReleaseImport& imports) noexcept;  // f363 -> f362
std::uint32_t allocate_or_abort(
    std::uint32_t bytes, const AllocationImport& imports) noexcept;  // f373 -> f369

}  // namespace florr::client::core

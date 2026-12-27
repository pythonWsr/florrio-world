#pragma once

#include <cstdint>

namespace florr::client::core {

// f362 is the allocator's internal release entry. f363 is the one-argument
// wrapper used by generated ownership helpers.
struct ReleaseImport {
  void* context;
  void (*release)(void* context, std::uint32_t address) noexcept;
};

// f373 is the public allocation wrapper around f369.  The allocator is
// supplied by the embedding host because f369 owns the wasm heap metadata.
struct AllocationImport {
  void* context;
  std::uint32_t (*allocate)(void* context, std::uint32_t bytes) noexcept;
  [[noreturn]] void (*abort)(void* context) noexcept;
};

void release_allocation(std::uint32_t address,
                        const ReleaseImport& imports) noexcept;  // f363 -> f362
std::uint32_t allocate_or_abort(std::uint32_t bytes,
                                const AllocationImport& imports) noexcept;  // f373 -> f369
std::uint32_t identity(std::uint32_t value) noexcept;             // f364
std::uint32_t zero(std::uint32_t value) noexcept;                 // f434
std::uint32_t one(std::uint32_t value) noexcept;                  // f461
void noop(std::uint32_t first, std::uint32_t second,
          std::uint32_t third) noexcept;                          // f474

}  // namespace florr::client::core

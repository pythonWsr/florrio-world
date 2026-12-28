#pragma once

#include "host/linear_memory.hpp"
#include "core/ref_counted.hpp"

#include <cstdint>

namespace florr::client::host {

// Compatibility boundary for the recovered call_indirect table. The
// semantic core never sees a Wasm table index or a receiver address.
struct IndirectCallImport {
  void* context;
  void (*invoke)(void* context, std::uint32_t table_index,
                 std::uint32_t receiver) noexcept;
};

// f419: release an object whose lifetime count is stored at +8. The object's
// vtable destructor slot is invoked only for the terminal decision.
void release_object(core::LinearMemory memory, std::uint32_t object,
                    const IndirectCallImport& indirect) noexcept;

// f534 and f578: release a holder selected from +8 or +4. A terminal holder
// release invokes its holder finalizer and then asks the holder object protocol
// to run its destructor, in that order.
void release_shared_holder(core::LinearMemory memory, std::uint32_t object,
                           const IndirectCallImport& indirect) noexcept;
void release_shared_holder_at_four(
    core::LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept;

// f669: install the concrete wrapper vtable, then release the holder at +4.
// Only the holder finalizer is invoked on terminal release.
std::uint32_t release_tagged_holder(
    core::LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept;

}  // namespace florr::client::host

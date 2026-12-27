#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// wasm call_indirect tables are represented by a host-side resolver.  The
// resolver receives the table index loaded from the object's vtable and the
// address that was passed as the receiver.
struct IndirectCallImport {
  void* context;
  void (*invoke)(void* context, std::uint32_t table_index,
                 std::uint32_t receiver) noexcept;
};

// f419: decrement the optional counter at object+8 and invoke the object's
// vtable destructor when the counter wraps from zero to -1.
void release_object(LinearMemory memory, std::uint32_t object,
                    const IndirectCallImport& indirect) noexcept;

// f534: release the holder stored at object+8.  The holder's count is at +4
// and its finalizer index is at *(holder)+8.
void release_shared_holder(LinearMemory memory, std::uint32_t object,
                           const IndirectCallImport& indirect) noexcept;

// f578 is the same holder protocol using object+4.
void release_shared_holder_at_four(LinearMemory memory, std::uint32_t object,
                                   const IndirectCallImport& indirect) noexcept;

// f669 installs the small vtable pointer used by this wrapper and decrements
// the holder at object+4.  The callback is invoked when the holder reaches -1.
std::uint32_t release_tagged_holder(
    LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept;

}  // namespace florr::client::core

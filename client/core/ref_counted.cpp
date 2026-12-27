#include "core/ref_counted.hpp"

namespace florr::client::core {
namespace {

void invoke_vtable(LinearMemory memory, std::uint32_t object,
                   std::uint32_t vtable_offset,
                   const IndirectCallImport& indirect) noexcept {
  const auto vtable = memory.load<std::uint32_t>(object);
  const auto table_index = memory.load<std::uint32_t>(vtable, vtable_offset);
  indirect.invoke(indirect.context, table_index, object);
}

void decrement_holder(LinearMemory memory, std::uint32_t holder,
                      std::uint32_t finalizer_offset,
                      const IndirectCallImport& indirect) noexcept {
  const auto count = memory.load<std::uint32_t>(holder, 4) - 1u;
  memory.store<std::uint32_t>(holder, 4, count);
  if (count != 0) return;
  const auto vtable = memory.load<std::uint32_t>(holder);
  const auto table_index = memory.load<std::uint32_t>(vtable, finalizer_offset);
  indirect.invoke(indirect.context, table_index, holder);
}

}  // namespace

void release_object(LinearMemory memory, std::uint32_t object,
                    const IndirectCallImport& indirect) noexcept {
  const auto counter = memory.load<std::uint32_t>(object, 8);
  if (counter != 0) {
    const auto remaining = counter - 1u;
    memory.store<std::uint32_t>(object, 8, remaining);
    if (remaining != 0xffffffffu) return;
  }
  invoke_vtable(memory, object, 16, indirect);
}

void release_shared_holder(LinearMemory memory, std::uint32_t object,
                           const IndirectCallImport& indirect) noexcept {
  const auto holder = memory.load<std::uint32_t>(object, 8);
  if (holder == 0) return;
  decrement_holder(memory, holder, 8, indirect);
  if (memory.load<std::uint32_t>(holder, 4) != 0) return;
  release_object(memory, holder, indirect);
}

void release_shared_holder_at_four(LinearMemory memory, std::uint32_t object,
                                   const IndirectCallImport& indirect) noexcept {
  const auto holder = memory.load<std::uint32_t>(object, 4);
  if (holder == 0) return;
  decrement_holder(memory, holder, 8, indirect);
  if (memory.load<std::uint32_t>(holder, 4) != 0) return;
  release_object(memory, holder, indirect);
}

std::uint32_t release_tagged_holder(
    LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept {
  // f669 writes the concrete vtable before touching the shared holder.
  memory.store<std::uint32_t>(object, 0, 4597736u);
  const auto holder = memory.load<std::uint32_t>(object, 4);
  const auto remaining = memory.load<std::uint32_t>(holder, 4) - 1u;
  memory.store<std::uint32_t>(holder, 4, remaining);
  if (remaining == 0xffffffffu) {
    const auto vtable = memory.load<std::uint32_t>(holder);
    const auto table_index = memory.load<std::uint32_t>(vtable, 8);
    indirect.invoke(indirect.context, table_index, holder);
  }
  return object;
}

}  // namespace florr::client::core

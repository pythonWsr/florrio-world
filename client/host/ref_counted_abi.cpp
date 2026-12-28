#include "host/ref_counted_abi.hpp"

namespace florr::client::host {
namespace {

void invoke_vtable(core::LinearMemory memory, std::uint32_t object,
                   std::uint32_t vtable_offset,
                   const IndirectCallImport& indirect) noexcept {
  const auto vtable = memory.load<std::uint32_t>(object);
  const auto table_index = memory.load<std::uint32_t>(vtable, vtable_offset);
  indirect.invoke(indirect.context, table_index, object);
}

void release_holder(core::LinearMemory memory, std::uint32_t holder,
                    const IndirectCallImport& indirect) noexcept {
  const auto count = memory.load<std::uint32_t>(holder, 4);
  core::SharedReleaseState state{count};
  const auto decision = core::release_shared_holder(state);
  memory.store<std::uint32_t>(holder, 4, state.count);
  if (decision != core::ReleaseDecision::finalize) return;

  // The holder finalizer runs before the holder's own destructor.
  invoke_vtable(memory, holder, 8, indirect);
  release_object(memory, holder, indirect);
}

}  // namespace

void release_object(core::LinearMemory memory, std::uint32_t object,
                    const IndirectCallImport& indirect) noexcept {
  const auto count = memory.load<std::uint32_t>(object, 8);
  core::ObjectReleaseState state{count};
  const auto decision = core::release_object(state);
  if (count != 0) memory.store<std::uint32_t>(object, 8, state.count);
  if (decision == core::ReleaseDecision::finalize) {
    invoke_vtable(memory, object, 16, indirect);
  }
}

void release_shared_holder(core::LinearMemory memory, std::uint32_t object,
                           const IndirectCallImport& indirect) noexcept {
  const auto holder = memory.load<std::uint32_t>(object, 8);
  if (holder == 0) return;
  release_holder(memory, holder, indirect);
}

void release_shared_holder_at_four(
    core::LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept {
  const auto holder = memory.load<std::uint32_t>(object, 4);
  if (holder == 0) return;
  release_holder(memory, holder, indirect);
}

std::uint32_t release_tagged_holder(
    core::LinearMemory memory, std::uint32_t object,
    const IndirectCallImport& indirect) noexcept {
  constexpr std::uint32_t wrapper_vtable = 4597736u;
  memory.store<std::uint32_t>(object, 0, wrapper_vtable);

  const auto holder = memory.load<std::uint32_t>(object, 4);
  const auto count = memory.load<std::uint32_t>(holder, 4);
  core::SharedReleaseState state{count};
  const auto decision = core::release_shared_holder(state);
  memory.store<std::uint32_t>(holder, 4, state.count);
  if (decision == core::ReleaseDecision::finalize) {
    invoke_vtable(memory, holder, 8, indirect);
  }
  return object;
}

}  // namespace florr::client::host

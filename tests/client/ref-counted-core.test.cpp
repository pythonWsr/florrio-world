#include "core/ref_counted.hpp"
#include "host/ref_counted_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <type_traits>

using florr::client::core::LinearMemory;
using florr::client::host::IndirectCallImport;
using florr::client::host::release_object;
using florr::client::host::release_shared_holder;
using florr::client::host::release_shared_holder_at_four;
using florr::client::host::release_tagged_holder;

namespace {

struct CandidateObject {};
static_assert(std::is_same_v<
              florr::client::core::CandidateOwner<CandidateObject>,
              std::shared_ptr<CandidateObject>>);

void typed_release_decisions() {
  using florr::client::core::ObjectReleaseState;
  using florr::client::core::ReleaseDecision;
  using florr::client::core::SharedReleaseState;

  ObjectReleaseState object{2};
  assert(object.release() == ReleaseDecision::retain && object.count == 1);
  assert(!object.terminal());
  assert(object.release() == ReleaseDecision::retain && object.count == 0);
  assert(!object.terminal());
  assert(object.release() == ReleaseDecision::finalize && object.count == 0);
  assert(object.terminal());

  SharedReleaseState holder{2};
  assert(holder.release() == ReleaseDecision::retain && holder.count == 1);
  assert(holder.release() == ReleaseDecision::retain && holder.count == 0);
  assert(holder.release() == ReleaseDecision::finalize &&
         holder.count == std::numeric_limits<std::uint32_t>::max());
  assert(holder.terminal());
}

void candidate_objects_use_standard_ownership() {
  florr::client::core::CandidateOwner<CandidateObject> first =
      std::make_shared<CandidateObject>();
  const auto second = first;
  assert(first.use_count() == 2);
  assert(second != nullptr);
}

struct Calls {
  std::array<std::uint32_t, 8> indices{};
  std::array<std::uint32_t, 8> receivers{};
  std::size_t count{};

  static void invoke(void* context, std::uint32_t table_index,
                     std::uint32_t receiver) noexcept {
    auto& calls = *static_cast<Calls*>(context);
    assert(calls.count < calls.indices.size());
    calls.indices[calls.count] = table_index;
    calls.receivers[calls.count] = receiver;
    ++calls.count;
  }

  [[nodiscard]] IndirectCallImport import() noexcept {
    return {this, invoke};
  }
};

void object_protocol_finalizes_only_at_zero() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t object = 0;
  constexpr std::uint32_t vtable = 64;
  memory.store<std::uint32_t>(object, 0, vtable);
  memory.store<std::uint32_t>(vtable, 16, 41);

  Calls calls;
  memory.store<std::uint32_t>(object, 8, 1);
  release_object(memory, object, calls.import());
  assert(memory.load<std::uint32_t>(object, 8) == 0);
  assert(calls.count == 0);

  release_object(memory, object, calls.import());
  assert(memory.load<std::uint32_t>(object, 8) == 0);
  assert(calls.count == 1 && calls.indices[0] == 41 &&
         calls.receivers[0] == object);
}

void holder_protocol_only_releases_on_zero_underflow() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t object = 0;
  constexpr std::uint32_t holder = 32;
  constexpr std::uint32_t vtable = 64;
  memory.store<std::uint32_t>(object, 8, holder);
  memory.store<std::uint32_t>(holder, 0, vtable);
  memory.store<std::uint32_t>(vtable, 8, 17);
  memory.store<std::uint32_t>(vtable, 16, 19);

  Calls calls;
  memory.store<std::uint32_t>(holder, 4, 1);
  release_shared_holder(memory, object, calls.import());
  assert(memory.load<std::uint32_t>(holder, 4) == 0);
  assert(calls.count == 0);

  memory.store<std::uint32_t>(holder, 4, 0);
  release_shared_holder(memory, object, calls.import());
  assert(memory.load<std::uint32_t>(holder, 4) == 0xffffffffu);
  assert(calls.count == 2);
  assert(calls.indices[0] == 17 && calls.indices[1] == 19);
  assert(calls.receivers[0] == holder && calls.receivers[1] == holder);
}

void offset_four_uses_the_same_holder_protocol() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t object = 0;
  constexpr std::uint32_t holder = 32;
  constexpr std::uint32_t vtable = 64;
  memory.store<std::uint32_t>(object, 4, holder);
  memory.store<std::uint32_t>(holder, 0, vtable);
  memory.store<std::uint32_t>(vtable, 8, 23);
  memory.store<std::uint32_t>(vtable, 16, 29);
  memory.store<std::uint32_t>(holder, 4, 0);

  Calls calls;
  release_shared_holder_at_four(memory, object, calls.import());
  assert(memory.load<std::uint32_t>(holder, 4) == 0xffffffffu);
  assert(calls.count == 2);
  assert(calls.indices[0] == 23 && calls.indices[1] == 29);
}

void tagged_holder_invokes_only_the_holder_finalizer() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t object = 0;
  constexpr std::uint32_t holder = 32;
  constexpr std::uint32_t holder_vtable = 64;
  memory.store<std::uint32_t>(object, 4, holder);
  memory.store<std::uint32_t>(holder, 0, holder_vtable);
  memory.store<std::uint32_t>(holder, 4, 0);
  memory.store<std::uint32_t>(holder_vtable, 8, 31);

  Calls calls;
  assert(release_tagged_holder(memory, object, calls.import()) == object);
  assert(memory.load<std::uint32_t>(object) == 4597736u);
  assert(memory.load<std::uint32_t>(holder, 4) == 0xffffffffu);
  assert(calls.count == 1 && calls.indices[0] == 31 &&
         calls.receivers[0] == holder);
}

}  // namespace

int main() {
  typed_release_decisions();
  candidate_objects_use_standard_ownership();
  object_protocol_finalizes_only_at_zero();
  holder_protocol_only_releases_on_zero_underflow();
  offset_four_uses_the_same_holder_protocol();
  tagged_holder_invokes_only_the_holder_finalizer();
}

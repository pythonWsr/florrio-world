#include "host/state_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using florr::client::core::LinearMemory;
using florr::client::host::exchange_sentinel_state;
using florr::client::host::update_cursor_state;

namespace {

void sentinel_adapter_reads_and_writes_only_the_boundary() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t caller = 0;
  constexpr std::uint32_t global = 32;
  constexpr std::uint32_t sentinel = 6579704u;
  memory.store<std::uint32_t>(global, 0, sentinel);
  assert(exchange_sentinel_state(memory, caller, 0, global, sentinel) == caller);
  assert(memory.load<std::uint32_t>(caller) == 0xffffffffu);
  assert(memory.load<std::uint32_t>(global) == sentinel);

  exchange_sentinel_state(memory, caller, 19, global, sentinel);
  assert(memory.load<std::uint32_t>(caller) == 0xffffffffu);
  assert(memory.load<std::uint32_t>(global) == 19);
}

void cursor_adapter_writes_typed_results() {
  std::array<std::byte, 256> bytes{};
  LinearMemory memory(bytes);
  constexpr std::uint32_t object = 0;
  memory.store<std::int32_t>(object, 4, 100);
  memory.store<std::int32_t>(object, 8, 120);
  memory.store<std::int32_t>(object, 44, 130);
  update_cursor_state(memory, object, 40);
  assert(memory.load<std::int64_t>(object, 112) == 40);
  assert(memory.load<std::int64_t>(object, 120) == 30);
  assert(memory.load<std::int32_t>(object, 104) == 120);
}

}  // namespace

int main() {
  sentinel_adapter_reads_and_writes_only_the_boundary();
  cursor_adapter_writes_typed_results();
}

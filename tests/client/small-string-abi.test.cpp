#include "core/small_string.hpp"
#include "host/small_string_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using florr::client::core::LinearMemory;
using florr::client::core::MemoryCopyImport;
using florr::client::core::SmallStringImports;
using florr::client::core::compare_small_string;
using florr::client::core::construct_small_string;
using florr::client::core::assign_small_string;
using florr::client::core::append_small_string;
using florr::client::core::move_assign_small_string;
using florr::client::core::reserve_small_string;
using florr::client::core::push_small_string_byte;
using florr::client::core::destroy_small_string;
using florr::client::core::grow_preserve_small_string;
using florr::client::core::grow_replace_small_string;
using florr::client::host::SmallStringAbi;
using florr::client::host::SmallStringCapacity;

namespace {

struct Arena {
  std::uint32_t next{128};
  std::vector<std::uint32_t> requests;
  std::vector<std::uint32_t> releases;
  LinearMemory* memory{};
  void (*on_allocate)(Arena&) noexcept{};
  bool allocation_fails{};

  static std::uint32_t allocate(void* context, std::uint32_t bytes) noexcept {
    auto& arena = *static_cast<Arena*>(context);
    arena.requests.push_back(bytes);
    const auto result = arena.next;
    arena.next += bytes + 16;
    if (arena.on_allocate != nullptr) arena.on_allocate(arena);
    return arena.allocation_fails ? 0 : result;
  }

  static void release(void* context, std::uint32_t address) noexcept {
    static_cast<Arena*>(context)->releases.push_back(address);
  }

  static void abort(void*) noexcept { __builtin_trap(); }

  [[nodiscard]] SmallStringImports imports() noexcept {
    return SmallStringImports{
        MemoryCopyImport{nullptr, nullptr}, this, allocate, release, abort};
  }
};

void write_bytes(std::array<std::byte, 2048>& bytes, std::uint32_t address,
                 std::string_view value, bool terminator = true) {
  std::memcpy(bytes.data() + address, value.data(), value.size());
  if (terminator) bytes[address + value.size()] = std::byte{0};
}

std::string value(LinearMemory memory, std::uint32_t address) {
  return SmallStringAbi(memory, address).value();
}

void capacity_policy_matches_wasm_growth() {
  assert(SmallStringCapacity::allocation_for(10) == 11);
  assert(SmallStringCapacity::allocation_for(11) == 16);
  assert(SmallStringCapacity::allocation_for(31) == 32);
  assert(SmallStringCapacity::grown_allocation(10, 1) == 32);
  assert(SmallStringCapacity::grown_allocation(16, 1) == 48);
  assert(SmallStringCapacity::grown_allocation(2147483623u, 1) ==
         SmallStringCapacity::maximum_size);
  assert(compare_small_string("abc", "abc") == 0);
  assert(compare_small_string("abc", "abd") < 0);
  assert(compare_small_string("abcd", "abc") > 0);
}

void construction_and_reserve_use_typed_values() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  auto imports = arena.imports();
  constexpr std::uint32_t object = 0;
  write_bytes(bytes, 32, "short");
  construct_small_string(memory, object, 32, 5, imports);
  assert(value(memory, object) == "short");
  assert(SmallStringAbi(memory, object).state().capacity == 10);
  assert(bytes[32 + 5] == std::byte{0});
  write_bytes(bytes, 64, "eleven-bytes");
  construct_small_string(memory, object, 64, 12, imports);
  assert(value(memory, object) == "eleven-bytes");
  const auto state = SmallStringAbi(memory, object).state();
  assert(state.heap && state.capacity == 15);
  assert(arena.requests.size() == 1 && arena.requests.front() == 16);
  reserve_small_string(memory, object, 40, imports);
  const auto reserved = SmallStringAbi(memory, object).state();
  assert(value(memory, object) == "eleven-bytes");
  assert(reserved.heap && reserved.capacity == 47);
  assert(arena.requests.back() == 48);
  assert(arena.releases.size() == 1 && arena.releases.front() == state.data);
}

void assignment_append_and_push_preserve_growth_rules() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  auto imports = arena.imports();
  constexpr std::uint32_t object = 0;
  write_bytes(bytes, 32, "abc");
  construct_small_string(memory, object, 32, 3, imports);
  write_bytes(bytes, 64, "0123456789X");
  assign_small_string(memory, object, 64, 11, imports);
  assert(value(memory, object) == "0123456789X");
  auto state = SmallStringAbi(memory, object).state();
  assert(state.heap && state.capacity == 31);
  assert(arena.requests.back() == 32);
  write_bytes(bytes, 96, "YZ");
  append_small_string(memory, object, 96, 2, imports);
  assert(value(memory, object) == "0123456789XYZ");
  const auto before_push = SmallStringAbi(memory, object).state();
  for (const auto byte : std::string_view("abcdefghijklmnop")) {
    push_small_string_byte(memory, object,
                           static_cast<std::uint8_t>(byte), imports);
  }
  assert(value(memory, object) == "0123456789XYZabcdefghijklmnop");
  assert(SmallStringAbi(memory, object).state().capacity >=
         before_push.capacity);
}

void move_assignment_transfers_heap_ownership() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  auto imports = arena.imports();
  constexpr std::uint32_t destination = 0;
  constexpr std::uint32_t source = 32;
  write_bytes(bytes, 64, "destination that allocates");
  write_bytes(bytes, 96, "source that allocates");
  construct_small_string(memory, destination, 64, 25, imports);
  construct_small_string(memory, source, 96, 21, imports);
  const auto old_destination = SmallStringAbi(memory, destination).state().data;
  const auto source_data = SmallStringAbi(memory, source).state().data;
  move_assign_small_string(memory, destination, source, imports);
  assert(SmallStringAbi(memory, destination).state().data == source_data);
  assert(SmallStringAbi(memory, destination).state().size == 21);
  assert(value(memory, destination) == "source that allocates");
  assert(arena.releases.size() == 1 && arena.releases.front() == old_destination);
  assert(SmallStringAbi(memory, source).state().size == 0);
  destroy_small_string(memory, destination, imports);
  assert(arena.releases.size() == 2 && arena.releases.back() == source_data);
}

void assignment_and_growing_append_accept_aliases() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  const auto imports = arena.imports();
  write_bytes(bytes, 32, "0123456789");
  construct_small_string(memory, 0, 32, 10, imports);
  assign_small_string(memory, 0, 2, 8, imports);
  assert(value(memory, 0) == "23456789");
  append_small_string(memory, 0, 0, 8, imports);
  assert(value(memory, 0) == "2345678923456789");

  const auto before = SmallStringAbi(memory, 0).state();
  assert(before.heap && before.capacity == 31);
  append_small_string(memory, 0, before.data, before.size, imports);
  assert(value(memory, 0) == "23456789234567892345678923456789");
  assert(arena.releases.size() == 1 && arena.releases.front() == before.data);

  const auto grown = SmallStringAbi(memory, 0).state();
  assign_small_string(memory, 0, grown.data + 3, 7, imports);
  assert(value(memory, 0) == "5678923");
}

void reserve_reloads_source_after_allocator_callback() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  arena.memory = &memory;
  const auto imports = arena.imports();
  write_bytes(bytes, 32, "abc");
  construct_small_string(memory, 0, 32, 3, imports);
  arena.on_allocate = [](Arena& self) noexcept {
    const std::string_view replacement("changed");
    std::memcpy(self.memory->region(0, replacement.size() + 1).data(),
                replacement.data(), replacement.size() + 1);
    self.memory->store<std::uint8_t>(0, 11, 7);
  };
  reserve_small_string(memory, 0, 40, imports);
  const auto after = SmallStringAbi(memory, 0).state();
  assert(after.heap && after.size == 3 && after.capacity == 47);
  assert(value(memory, 0) == "cha");
  assert(std::memcmp(memory.region(after.data, 8).data(), "changed", 8) == 0);
}

void destruction_and_self_move_keep_legacy_ownership_behavior() {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  const auto imports = arena.imports();
  write_bytes(bytes, 32, "a string that allocates");
  construct_small_string(memory, 0, 32, 23, imports);
  const auto first_data = SmallStringAbi(memory, 0).state().data;
  std::array<std::byte, 12> representation{};
  std::memcpy(representation.data(), bytes.data(), representation.size());
  assert(destroy_small_string(memory, 0, imports) == 0);
  assert(std::memcmp(representation.data(), bytes.data(),
                     representation.size()) == 0);
  assert(arena.releases.size() == 1 && arena.releases.back() == first_data);

  construct_small_string(memory, 0, 32, 23, imports);
  const auto second_data = SmallStringAbi(memory, 0).state().data;
  move_assign_small_string(memory, 0, 0, imports);
  assert(value(memory, 0).empty());
  assert(!SmallStringAbi(memory, 0).state().heap);
  assert(arena.releases.size() == 2 && arena.releases.back() == second_data);
}

void preserve_growth_changes_storage_not_size_or_terminator() {
  std::array<std::byte, 2048> bytes;
  bytes.fill(std::byte{0x5a});
  LinearMemory memory(bytes);
  Arena arena;
  const auto imports = arena.imports();
  write_bytes(bytes, 32, "source that allocates");
  construct_small_string(memory, 0, 32, 21, imports);
  const auto before = SmallStringAbi(memory, 0).state();
  grow_preserve_small_string(memory, 0, before.capacity, 12, before.size, 7,
                              imports);
  const auto after = SmallStringAbi(memory, 0).state();
  assert(after.size == before.size && after.capacity == 63);
  assert(value(memory, 0) == "source that allocates");
  assert(memory.load<std::uint8_t>(after.data, after.size) == 0x5a);
  assert(arena.releases.size() == 1 && arena.releases.front() == before.data);
}

void run_trap(std::string_view mode) {
  std::array<std::byte, 2048> bytes{};
  LinearMemory memory(bytes);
  Arena arena;
  const auto imports = arena.imports();
  if (mode == "construction-length") {
    construct_small_string(memory, 0, 32, 0xfffffff0u, imports);
  } else if (mode == "reserve-length") {
    reserve_small_string(memory, 0, 0xfffffff0u, imports);
  } else if (mode == "comparison-npos") {
    compare_small_string(memory, 0, 32,
                          std::numeric_limits<std::uint32_t>::max(), imports);
  } else if (mode == "replace-overflow") {
    grow_replace_small_string(memory, 0, 10, 0xffffffe5u, 0, 0, 0, 0, 32,
                               imports);
  } else if (mode == "preserve-overflow") {
    grow_preserve_small_string(memory, 0, 10, 0xffffffe6u, 0, 0, imports);
  } else if (mode == "failed-allocation") {
    arena.allocation_fails = true;
    construct_small_string(memory, 0, 32, 11, imports);
  } else {
    assert(false);
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    run_trap(argv[1]);
    return 0;
  }
  capacity_policy_matches_wasm_growth();
  construction_and_reserve_use_typed_values();
  assignment_append_and_push_preserve_growth_rules();
  move_assignment_transfers_heap_ownership();
  assignment_and_growing_append_accept_aliases();
  reserve_reloads_source_after_allocator_callback();
  destruction_and_self_move_keep_legacy_ownership_behavior();
  preserve_growth_changes_storage_not_size_or_terminator();
}

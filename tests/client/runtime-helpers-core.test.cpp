#include "core/runtime_helpers.hpp"
#include "core/trivial_helpers.hpp"
#include "host/runtime_helpers_abi.hpp"
#include "host/trivial_helpers_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace core = florr::client::core;

namespace {

struct Allocator {
  std::uint32_t allocation{64};
  std::uint32_t requested{};
  std::uint32_t released{};
  bool aborted{};

  static std::uint32_t allocate(void* context, std::uint32_t bytes) noexcept {
    auto& self = *static_cast<Allocator*>(context);
    self.requested = bytes;
    return self.allocation;
  }

  static void release(void* context, std::uint32_t address) noexcept {
    static_cast<Allocator*>(context)->released = address;
  }

  static void abort(void* context) noexcept {
    static_cast<Allocator*>(context)->aborted = true;
  }

  core::AllocationImport allocation_import() noexcept {
    return {this, allocate, abort};
  }

  core::ReleaseImport release_import() noexcept {
    return {this, release};
  }
};

void allocation_and_release() {
  Allocator allocator;
  assert(core::allocate_or_abort(27, allocator.allocation_import()) == 64);
  assert(allocator.requested == 27);
  assert(!allocator.aborted);

  assert(core::allocate_or_abort(0, allocator.allocation_import()) == 64);
  assert(allocator.requested == 1);
  assert(!allocator.aborted);

  core::release_allocation(64, allocator.release_import());
  assert(allocator.released == 64);
  core::release_allocation(0, allocator.release_import());
  assert(allocator.released == 0);
}

void trivial_operations() {
  constexpr std::uint32_t value = 0xfedcba98;
  assert(core::identity(value) == value);
  assert(core::zero(value) == 0);
  assert(core::one(value) == 1);
  core::noop(1, 2, 3);
  assert(core::return_zero3(1, 2, 3) == 0);
  assert(core::return_zero2(1, 2) == 0);
  assert(core::return_one2(1, 2) == 1);
  assert(core::return_second(1, value) == value);
  assert(core::return_minus_one(1, 2) == -1);

  std::array<std::byte, 64> bytes{};
  core::LinearMemory memory(bytes);
  core::store_fixed_word(memory, 8, 123);
  assert(memory.load<std::uint32_t>(8) == 0x04000302u);
  assert(memory.load<std::uint32_t>(4) == 0);
  assert(memory.load<std::uint32_t>(12) == 0);
  assert(core::store_two_and_return_three(
             memory, 1, 2, value, 3, 16, 0x12345678, 4, 24) == 3);
  assert(memory.load<std::uint32_t>(16) == value);
  assert(memory.load<std::uint32_t>(24) == 0x12345678);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) {
    const std::string_view mode(argv[1]);
    if (mode == "unreachable") core::unreachable_helper();
    if (mode == "failed-allocation") {
      Allocator allocator{.allocation = 0};
      core::allocate_or_abort(32, allocator.allocation_import());
      return 9;
    }
    return 8;
  }
  allocation_and_release();
  trivial_operations();
}

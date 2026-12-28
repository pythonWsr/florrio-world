#include "host/runtime_helpers_abi.hpp"
#include "host/small_value_objects_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace {

using namespace florr::client::core;

struct Allocator {
  LinearMemory memory;
  std::uint32_t next{128};
  std::vector<std::uint32_t> requests;
  bool update_source{};

  explicit Allocator(LinearMemory memory) noexcept : memory(memory) {}

  static std::uint32_t allocate(void* context, std::uint32_t bytes) noexcept {
    auto& state = *static_cast<Allocator*>(context);
    state.requests.push_back(bytes);
    const auto result = state.next;
    state.next += bytes;
    if (state.update_source) {
      state.memory.store<std::uint16_t>(3, 0, 0xfedcu);
      state.memory.store<std::uint8_t>(3, 2, 0xabu);
    }
    return result;
  }

  static void abort(void*) noexcept { __builtin_trap(); }

  AllocationImport imports() noexcept {
    return {this, &Allocator::allocate, &Allocator::abort};
  }
};

void constructors_preserve_the_narrow_layout() {
  std::array<std::byte, 512> bytes;
  bytes.fill(std::byte{0xa5});
  const LinearMemory memory(bytes);
  memory.store<std::uint16_t>(3, 0, 0x1234);
  memory.store<std::uint8_t>(3, 2, 0x5a);
  Allocator allocator{memory};
  const auto stateless = construct_8_byte_value(memory, 3, allocator.imports());
  const auto accumulated = construct_24_byte_value(memory, 3, allocator.imports());
  const auto phased = construct_32_byte_value(memory, 3, allocator.imports());
  assert((allocator.requests == std::vector<std::uint32_t>{8, 24, 32}));
  for (const auto object : {stateless, accumulated, phased}) {
    assert(memory.load<std::uint16_t>(object, 4) == 0x1234);
    assert(memory.load<std::uint8_t>(object, 6) == 0x5a);
    assert(memory.load<std::uint8_t>(object, 7) == 0xa5);
  }
  assert(memory.load<std::uint32_t>(stateless) == 4432928u);
  assert(memory.load<std::uint32_t>(accumulated) == 4432576u);
  assert(memory.load<std::uint32_t>(phased) == 4432704u);
  for (const auto object : {accumulated, phased}) {
    assert(memory.load<std::uint32_t>(object, 8) == 0);
    assert(memory.load<std::uint32_t>(object, 12) == 0xa5a5a5a5u);
    assert(memory.load<std::uint64_t>(object, 16) == 0);
  }
  assert(memory.load<std::uint64_t>(phased, 24) == 0);
  assert(memory.load<std::uint8_t>(phased, 32) == 0xa5);
}

void allocation_happens_before_the_descriptor_read() {
  std::array<std::byte, 512> bytes{};
  const LinearMemory memory(bytes);
  Allocator allocator{memory};
  allocator.update_source = true;
  const auto object = construct_24_byte_value(memory, 3, allocator.imports());
  assert(memory.load<std::uint16_t>(object, 4) == 0xfedcu);
  assert(memory.load<std::uint8_t>(object, 6) == 0xabu);
}

void typed_state_uses_float_and_double_fields() {
  std::array<std::byte, 128> bytes;
  bytes.fill(std::byte{0xa5});
  const LinearMemory memory(bytes);
  SmallValueObject value = make_scalar_phase_value_object({17, 255});
  auto& state = std::get<ScalarPhaseValueObject>(value);
  state.scalar = -0.25f;
  state.accumulated_delta = 123.125;
  state.phase = -1.5;
  florr::client::host::write_small_value_object(memory, 16, value);
  assert(memory.load<float>(16, 8) == -0.25f);
  assert(memory.load<double>(16, 16) == 123.125);
  assert(memory.load<double>(16, 24) == -1.5);
  assert(memory.load<std::uint32_t>(16, 12) == 0xa5a5a5a5u);
}

}  // namespace

int main() {
  constructors_preserve_the_narrow_layout();
  allocation_happens_before_the_descriptor_read();
  typed_state_uses_float_and_double_fields();
}

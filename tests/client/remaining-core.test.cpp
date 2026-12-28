#include "core/array_helpers.hpp"
#include "core/experience.hpp"
#include "core/small_value_objects.hpp"
#include "core/swiss_table.hpp"
#include "core/tagged_value.hpp"
#include "core/visual_constants.hpp"
#include "host/array_helpers_abi.hpp"
#include "host/runtime_helpers_abi.hpp"
#include "host/small_value_objects_abi.hpp"
#include "host/swiss_table_abi.hpp"
#include "host/tagged_value_abi.hpp"
#include "host/visual_constants_abi.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using florr::client::core::LinearMemory;

struct Allocator {
  std::uint32_t next{128};

  static std::uint32_t allocate(void* context, std::uint32_t bytes) noexcept {
    auto& self = *static_cast<Allocator*>(context);
    const auto address = self.next;
    self.next += bytes + 16;
    return address;
  }

  static void abort(void*) noexcept {
    __builtin_trap();
  }
};

void array_helpers_are_value_preserving() {
  std::array<std::byte, 128> bytes{};
  const LinearMemory memory(bytes);
  memory.store<std::uint32_t>(0, 0, 0x11223344u);
  memory.store<std::uint32_t>(4, 0, 0x55667788u);
  memory.store<std::uint32_t>(8, 0, 0x99aabbccu);
  florr::client::core::copy_words_forward(memory, 32, 0, 3);
  assert(memory.load<std::uint32_t>(32) == 0x11223344u);
  assert(memory.load<std::uint32_t>(36) == 0x55667788u);
  assert(memory.load<std::uint32_t>(40) == 0x99aabbccu);

  memory.store<std::uint8_t>(64, 0, 1);
  memory.store<std::uint8_t>(65, 0, 2);
  memory.store<std::uint8_t>(66, 0, 3);
  memory.store<std::uint8_t>(67, 0, 4);
  florr::client::core::reverse_bytes(memory, 64, 68);
  assert(memory.load<std::uint8_t>(64) == 4);
  assert(memory.load<std::uint8_t>(67) == 1);

  memory.store<std::uint32_t>(80, 0, 1);
  memory.store<std::uint32_t>(84, 0, 2);
  memory.store<std::uint32_t>(88, 0, 3);
  florr::client::core::reverse_words(memory, 80, 92);
  assert(memory.load<std::uint32_t>(80) == 3);
  assert(memory.load<std::uint32_t>(84) == 2);
  assert(memory.load<std::uint32_t>(88) == 1);
}

void swiss_table_finds_first_empty_slot() {
  std::array<std::byte, 256> bytes{};
  const LinearMemory memory(bytes);
  const std::uint32_t controls = 32;
  const std::uint32_t result = 160;
  memory.store<std::uint64_t>(controls, 0, 0x8080808080808080ull);
  memory.store<std::uint64_t>(controls, 8, 0x8080808080808080ull);
  florr::client::core::find_first_available_slot(memory, result, controls, 15, 0);
  assert(memory.load<std::uint32_t>(result) == 0);
  assert(memory.load<std::uint32_t>(result, 4) == 0);

  memory.store<std::uint64_t>(controls, 0, 0xffffffffffffffffull);
  florr::client::core::find_first_available_slot(memory, result, controls, 15, 0);
  assert(memory.load<std::uint32_t>(result) == 8);
  assert(memory.load<std::uint32_t>(result, 4) == 8);
}

void tagged_values_keep_scalar_width_and_sign() {
  std::array<std::byte, 256> bytes{};
  const LinearMemory memory(bytes);
  memory.store<std::uint32_t>(16, 0, 0xffffffffu);
  florr::client::core::write_u32_value(memory, 64, 0, 16);
  assert(memory.load<std::uint32_t>(64) == 6);
  assert(memory.load<std::uint64_t>(64, 8) == 0xffffffffull);

  memory.store<std::int8_t>(20, 0, -2);
  florr::client::core::write_i8_value(memory, 80, 0, 20);
  assert(memory.load<std::uint32_t>(80) == 6);
  assert(memory.load<std::uint64_t>(80, 8) == 0xfffffffffffffffeull);

  memory.store<std::uint8_t>(24, 0, 7);
  florr::client::core::write_byte_value(memory, 96, 0, 24);
  assert(memory.load<std::uint32_t>(96) == 1);
  assert(memory.load<std::uint8_t>(96, 8) == 7);
}

void visual_constants_follow_record_tags() {
  std::array<std::byte, 128> bytes{};
  const LinearMemory memory(bytes);
  memory.store<std::uint8_t>(16, 4, 59);
  assert(florr::client::core::visual_scale_30_or_10(memory, 16) == 30.0f);
  assert(florr::client::core::visual_scale_50_or_25(memory, 16) == 50.0f);
  memory.store<std::uint8_t>(16, 4, 61);
  assert(florr::client::core::visual_scale_30_or_10(memory, 16) == 10.0f);
  assert(florr::client::core::visual_scale_50_or_25(memory, 16) == 25.0f);
  memory.store<std::uint8_t>(16, 4, 72);
  assert(florr::client::core::visual_is_72(memory, 16) == 1);
  assert(florr::client::core::visual_flag_72(memory, 16) == 2.0f);
  assert(florr::client::core::visual_scale_30_or_15(memory, 16) == 30.0f);
  memory.store<std::uint8_t>(16, 4, 23);
  assert(florr::client::core::visual_scale_10_or_20(memory, 16) == 20.0f);
  memory.store<std::uint8_t>(16, 4, 24);
  assert(florr::client::core::visual_scale_10_or_20(memory, 16) == 10.0f);
}

void small_value_constructors_preserve_header_and_clear_payload() {
  std::array<std::byte, 512> bytes{};
  const LinearMemory memory(bytes);
  memory.store<std::uint16_t>(16, 0, 0x1234u);
  memory.store<std::uint8_t>(16, 2, 0xabu);
  Allocator allocator;
  const florr::client::core::AllocationImport imports{
      &allocator, &Allocator::allocate, &Allocator::abort};

  const auto object = florr::client::core::construct_24_byte_value(memory, 16, imports);
  assert(memory.load<std::uint32_t>(object) == 4432576u);
  assert(memory.load<std::uint16_t>(object, 4) == 0x1234u);
  assert(memory.load<std::uint8_t>(object, 6) == 0xabu);
  assert(memory.load<std::uint32_t>(object, 8) == 0);
  assert(memory.load<std::uint64_t>(object, 16) == 0);

  const auto wide = florr::client::core::construct_32_byte_value(memory, 16, imports);
  assert(memory.load<std::uint32_t>(wide) == 4432704u);
  assert(memory.load<std::uint64_t>(wide, 16) == 0);
  assert(memory.load<std::uint64_t>(wide, 24) == 0);
}

void experience_state_respects_level_boundaries() {
  using florr::client::core::ExperienceState;
  using florr::client::core::experience_cost;
  using florr::client::core::update_experience;
  assert(experience_cost(1) == 15);
  assert(experience_cost(2) == 210);
  assert(experience_cost(3) == 340);
  ExperienceState state{};
  update_experience(state, 15);
  assert(state.total == 15 && state.displayed_level == 2 && state.remainder == 0);
  update_experience(state, 15);
  assert(state.displayed_level == 2 && state.remainder == 0);
  update_experience(state, 14);
  assert(state.total == 14 && state.displayed_level == 1 && state.remainder == 14);
  state = {100, 200, 0, 7};
  update_experience(state, 101);
  assert(state.total == 101 && state.displayed_level == 200 && state.remainder == 8);
}

}  // namespace

int main() {
  array_helpers_are_value_preserving();
  swiss_table_finds_first_empty_slot();
  tagged_values_keep_scalar_width_and_sign();
  visual_constants_follow_record_tags();
  small_value_constructors_preserve_header_and_clear_payload();
  experience_state_respects_level_boundaries();
}

#include "core/swiss_table.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

namespace core = florr::client::core;

void sequence_keeps_triangular_group_displacements() {
  core::ProbeSequence sequence(63, 6u << 7);
  constexpr std::array<std::uint32_t, 8> groups{6, 14, 30, 54, 22, 62, 46, 38};
  for (std::size_t index = 0; index < groups.size(); ++index) {
    assert(sequence.group() == groups[index]);
    assert(sequence.displacement() == index * 8);
    sequence.advance();
  }
  assert(core::ProbeSequence::valid_mask(0));
  assert(core::ProbeSequence::valid_mask(1));
  assert(core::ProbeSequence::valid_mask(3));
  assert(core::ProbeSequence::valid_mask(0xffffffffu));
  assert(!core::ProbeSequence::valid_mask(2));
  assert(!core::ProbeSequence::valid_mask(8));
}

void control_tags_select_the_first_available_byte() {
  std::array<std::uint8_t, 15> controls{};
  for (std::uint32_t tag = 0; tag < 256; ++tag) {
    controls.fill(0xff);
    controls[3] = static_cast<std::uint8_t>(tag);
    const auto result = core::find_first_available_slot(controls, 7, 0);
    if ((tag & 0x81u) == 0x80u) {
      assert(result.status == core::ProbeStatus::found);
      assert(result.slot == 3 && result.displacement == 0);
    } else {
      assert(result.status == core::ProbeStatus::full);
    }
  }
  controls.fill(0x80);
  const auto first = core::find_first_available_slot(controls, 7, 5u << 7);
  assert(first && first.slot == 5 && first.displacement == 0);
}

void mirror_tail_is_read_contiguously() {
  std::array<std::uint8_t, 71> controls{};
  controls.fill(0xff);
  controls[4] = 0xfe;
  controls[68] = controls[4];
  const auto result = core::find_first_available_slot(controls, 63, 6u << 7);
  assert(result && result.slot == 4 && result.displacement == 40);

  std::array<std::uint8_t, 11> tiny{};
  tiny.fill(0xff);
  tiny[8] = 0x80;
  const auto tail = core::find_first_available_slot(tiny, 3, 3u << 7);
  assert(tail && tail.slot == 0 && tail.displacement == 0);

  std::array<std::uint8_t, 8> single{};
  single.fill(0xff);
  single[7] = 0x80;
  const auto wrapped = core::find_first_available_slot(single, 0, 0);
  assert(wrapped && wrapped.slot == 0 && wrapped.displacement == 0);
}

void full_and_invalid_inputs_return_without_looping() {
  std::array<std::uint8_t, 71> controls{};
  controls.fill(0xff);
  const auto full = core::find_first_available_slot(controls, 63, 6u << 7);
  assert(full.status == core::ProbeStatus::full);
  assert(full.displacement == 56);
  assert(core::find_first_available_slot(controls, 8, 0).status ==
         core::ProbeStatus::invalid);
  assert(core::find_first_available_slot(
             std::span(controls).first(70), 63, 0).status ==
         core::ProbeStatus::invalid);
  assert(core::find_first_available_slot({}, 0, 0).status ==
         core::ProbeStatus::invalid);
  assert(core::find_first_available_slot(controls, 0xffffffffu, 0).status ==
         core::ProbeStatus::invalid);
}

}  // namespace

int main() {
  sequence_keeps_triangular_group_displacements();
  control_tags_select_the_first_available_byte();
  mirror_tail_is_read_contiguously();
  full_and_invalid_inputs_return_without_looping();
}

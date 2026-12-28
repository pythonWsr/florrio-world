#include "core/storage_helpers.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace core = florr::client::core;

namespace {

void constants_and_assignments_are_typed() {
  const auto invalid = core::invalid_storage_record();
  assert(invalid.value == 0);
  assert(invalid.marker == -1);
  assert(core::return_first_argument(0xfedcba98u) == 0xfedcba98u);

  const auto assigned = core::assign_storage_word(0x11223344u);
  assert(assigned.value == 0x11223344u);
  assert(assigned.result == 0);
  core::ActiveStorageRecord active;
  assert(core::activate_storage_record(active) == 0);
  assert(active.active);
  assert(core::activate_storage_record(active) == 0);
  assert(active.active);
  assert(core::nested_storage_word({0x55667788u}) == 0x55667788u);

  const auto six = core::cleared_six_storage_words();
  const auto three = core::cleared_three_storage_words();
  for (const auto word : six) assert(word == 0);
  for (const auto word : three) assert(word == 0);
  const auto edges = core::cleared_storage_edges();
  assert(edges.first == 0 && edges.last == 0);

  const auto tail = core::copy_storage_tail({0x1122334455667788ull, 29});
  assert(tail.words == 0x1122334455667788ull && tail.value == 29);
  assert(!core::record_tail_is_kind_two(std::nullopt));
  assert(core::record_tail_is_kind_two(2));
  assert(!core::record_tail_is_kind_two(1));
  assert(!core::record_tail_is_kind_two(255));

  const auto tagged = core::negative_991_storage_word(0xaabbccddu);
  assert(tagged.tag == -991 && tagged.value == 0xaabbccddu);
  assert(core::kStorageNegativeThousand == -1000);
  assert(core::kStorageNegative992 == -992);
  const auto color = core::small_storage_color();
  assert((color.channels == std::array<std::uint8_t, 3>{143, 56, 56}));
}

void byte_access_and_conditional_resets_are_semantic() {
  const std::array<std::byte, 3> bytes{
      std::byte{0xfe}, std::byte{0x12}, std::byte{0x34}};
  assert(core::read_first_byte(bytes) == 0xfe);
  assert(core::read_first_byte(std::span(bytes).last(1)) == 0x34);

  std::uint8_t flag = 0;
  assert(!core::reset_storage_flag(flag));
  assert(flag == 0);
  for (const auto value : {1, 2, 128, 255}) {
    flag = static_cast<std::uint8_t>(value);
    assert(core::reset_storage_flag(flag));
    assert(flag == 0);
  }

  core::DependentStorageFlags flags{0, 17};
  core::reset_dependent_storage_flags(flags);
  assert(flags.primary == 0 && flags.secondary == 17);
  flags = {13, 17};
  core::reset_dependent_storage_flags(flags);
  assert(flags.primary == 0 && flags.secondary == 0);
  flags = {13, 0};
  core::reset_dependent_storage_flags(flags);
  assert(flags.primary == 0 && flags.secondary == 0);
}

void record_copy_and_move_use_owning_values() {
  core::MovableStorageRecord source;
  for (std::size_t index = 0; index < source.fields.size(); ++index) {
    source.fields[index] = static_cast<std::byte>(index + 1);
  }
  source.value = 0x12345678u;
  const auto original_fields = source.fields;
  core::MovableStorageRecord destination;
  core::move_record_with_reset(destination, source);
  assert(destination.fields == original_fields);
  assert(destination.value == 0x12345678u);
  assert(source.fields == original_fields);
  assert(source.value == 0);

  core::move_record_with_reset(destination, destination);
  assert(destination.fields == original_fields);
  assert(destination.value == 0x12345678u);

  core::EffectStorageRecord effect;
  for (std::size_t index = 0; index < effect.fields.size(); ++index) {
    effect.fields[index] = static_cast<std::byte>(index + 17);
  }
  core::EffectStorageRecord copied;
  core::copy_effect_record(copied, effect);
  assert(copied.fields == effect.fields);
  assert(copied.active);
  assert(!effect.active);
  core::copy_effect_record(effect, effect);
  assert(effect.active);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) {
    if (std::string_view(argv[1]) == "empty-byte-view") {
      static_cast<void>(core::read_first_byte({}));
    }
    return 8;
  }
  constants_and_assignments_are_typed();
  byte_access_and_conditional_resets_are_semantic();
  record_copy_and_move_use_owning_values();
}

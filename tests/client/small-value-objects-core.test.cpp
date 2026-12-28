#include "core/small_value_objects.hpp"

#include <cassert>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace {

using namespace florr::client::core;

void constructors_keep_descriptors_and_reset_numeric_state() {
  static_assert(
      std::is_same_v<decltype(SmallValueDescriptor::discriminator), std::uint16_t>);
  static_assert(std::is_same_v<decltype(SmallValueDescriptor::tag), std::uint8_t>);
  static_assert(
      std::is_same_v<decltype(ScalarAccumulatorValueObject::scalar), float>);
  static_assert(std::is_same_v<
                decltype(ScalarAccumulatorValueObject::accumulated_delta), double>);
  static_assert(std::is_same_v<decltype(ScalarPhaseValueObject::phase), double>);
  const SmallValueDescriptor descriptor{0xfedcu, 0xabu};
  const auto stateless = make_stateless_value_object(descriptor);
  const auto accumulator = make_scalar_accumulator_value_object(descriptor);
  const auto phase = make_scalar_phase_value_object(descriptor);
  assert(stateless.descriptor.discriminator == 0xfedcu);
  assert(stateless.descriptor.tag == 0xabu);
  assert(accumulator.descriptor.discriminator == 0xfedcu);
  assert(accumulator.descriptor.tag == 0xabu);
  assert(accumulator.scalar == 0.0f);
  assert(accumulator.accumulated_delta == 0.0);
  assert(phase.descriptor.discriminator == 0xfedcu);
  assert(phase.descriptor.tag == 0xabu);
  assert(phase.scalar == 0.0f);
  assert(phase.accumulated_delta == 0.0);
  assert(phase.phase == 0.0);
}

void variant_owns_the_complete_state() {
  SmallValueDescriptor descriptor{12, 9};
  auto original =
      make_small_value_object(SmallValueKind::scalar_phase, descriptor);
  descriptor.discriminator = 7;
  auto& state = std::get<ScalarPhaseValueObject>(original);
  state.scalar = 0.25f;
  state.accumulated_delta = 123.5;
  state.phase = -2.75;
  auto copy = original;
  state.descriptor.tag = 4;
  state.scalar = 0.75f;
  state.phase = 5;
  const auto& copied_state = std::get<ScalarPhaseValueObject>(copy);
  assert(copied_state.descriptor.discriminator == 12);
  assert(copied_state.descriptor.tag == 9);
  assert(copied_state.scalar == 0.25f);
  assert(copied_state.accumulated_delta == 123.5);
  assert(copied_state.phase == -2.75);
  auto moved = std::move(copy);
  assert(small_value_kind(moved) == SmallValueKind::scalar_phase);
  assert(small_value_descriptor(moved).tag == 9);
  assert(std::get<ScalarPhaseValueObject>(moved).phase == -2.75);
}

void kind_selects_the_correct_typed_alternative() {
  for (const auto kind : {SmallValueKind::stateless,
                          SmallValueKind::scalar_accumulator,
                          SmallValueKind::scalar_phase}) {
    const auto object = make_small_value_object(kind, {65535, 255});
    assert(small_value_kind(object) == kind);
    assert(small_value_descriptor(object).discriminator == 65535);
    assert(small_value_descriptor(object).tag == 255);
  }
  const auto stateless =
      make_small_value_object(SmallValueKind::stateless, {});
  assert(std::get_if<StatelessValueObject>(&stateless) != nullptr);
  const auto accumulator =
      make_small_value_object(SmallValueKind::scalar_accumulator, {});
  assert(std::get_if<ScalarAccumulatorValueObject>(&accumulator) != nullptr);
}

}  // namespace

int main() {
  constructors_keep_descriptors_and_reset_numeric_state();
  variant_owns_the_complete_state();
  kind_selects_the_correct_typed_alternative();
}

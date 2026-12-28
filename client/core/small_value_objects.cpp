#include "core/small_value_objects.hpp"

namespace florr::client::core {

StatelessValueObject make_stateless_value_object(
    SmallValueDescriptor descriptor) noexcept {
  return {descriptor};
}

ScalarAccumulatorValueObject make_scalar_accumulator_value_object(
    SmallValueDescriptor descriptor) noexcept {
  return {descriptor, 0.0f, 0.0};
}

ScalarPhaseValueObject make_scalar_phase_value_object(
    SmallValueDescriptor descriptor) noexcept {
  return {descriptor, 0.0f, 0.0, 0.0};
}

SmallValueObject make_small_value_object(
    SmallValueKind kind, SmallValueDescriptor descriptor) noexcept {
  switch (kind) {
    case SmallValueKind::stateless:
      return make_stateless_value_object(descriptor);
    case SmallValueKind::scalar_accumulator:
      return make_scalar_accumulator_value_object(descriptor);
    case SmallValueKind::scalar_phase:
      return make_scalar_phase_value_object(descriptor);
  }
  __builtin_trap();
}

SmallValueKind small_value_kind(const SmallValueObject& value) noexcept {
  if (std::holds_alternative<StatelessValueObject>(value)) {
    return SmallValueKind::stateless;
  }
  if (std::holds_alternative<ScalarAccumulatorValueObject>(value)) {
    return SmallValueKind::scalar_accumulator;
  }
  return SmallValueKind::scalar_phase;
}

const SmallValueDescriptor& small_value_descriptor(
    const SmallValueObject& value) noexcept {
  return std::visit(
      [](const auto& state) noexcept -> const SmallValueDescriptor& {
        return state.descriptor;
      },
      value);
}

}  // namespace florr::client::core

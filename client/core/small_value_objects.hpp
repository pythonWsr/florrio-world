#pragma once

#include <cstdint>
#include <variant>

namespace florr::client::core {

struct SmallValueDescriptor {
  std::uint16_t discriminator{};
  std::uint8_t tag{};
};

struct StatelessValueObject {
  SmallValueDescriptor descriptor{};
};

struct ScalarAccumulatorValueObject {
  SmallValueDescriptor descriptor{};
  float scalar{};
  double accumulated_delta{};
};

struct ScalarPhaseValueObject {
  SmallValueDescriptor descriptor{};
  float scalar{};
  double accumulated_delta{};
  double phase{};
};

enum class SmallValueKind : std::uint8_t {
  stateless,
  scalar_accumulator,
  scalar_phase,
};

// Each alternative owns its state. No original vtable or allocator address is
// needed to construct, copy, or retain these values in semantic callers.
using SmallValueObject =
    std::variant<StatelessValueObject, ScalarAccumulatorValueObject,
                 ScalarPhaseValueObject>;

StatelessValueObject make_stateless_value_object(
    SmallValueDescriptor descriptor) noexcept;  // f857
ScalarAccumulatorValueObject make_scalar_accumulator_value_object(
    SmallValueDescriptor descriptor) noexcept;  // f710
ScalarPhaseValueObject make_scalar_phase_value_object(
    SmallValueDescriptor descriptor) noexcept;  // f1094
SmallValueObject make_small_value_object(
    SmallValueKind kind, SmallValueDescriptor descriptor) noexcept;
SmallValueKind small_value_kind(const SmallValueObject& value) noexcept;
const SmallValueDescriptor& small_value_descriptor(
    const SmallValueObject& value) noexcept;

}  // namespace florr::client::core

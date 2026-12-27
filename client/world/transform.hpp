#pragma once

#include "core/linear_memory.hpp"
#include "core/scalar_animation.hpp"

#include <cstdint>

namespace florr::client::world {

struct TransformTrigonometry {
  void* context;
  // Original f400 and f405, respectively.
  double (*sine)(void* context, double angle) noexcept;
  double (*cosine)(void* context, double angle) noexcept;
};

class TransformResolver {
 public:
  TransformResolver(core::LinearMemory memory, core::ScalarClock clock,
                    TransformTrigonometry trigonometry,
                    std::uint32_t& stack_pointer) noexcept
      : memory_(memory), clock_(clock), trigonometry_(trigonometry),
        stack_pointer_(stack_pointer) {}

  // f452: resolve cached world coordinates at +360/+368 and angle at +376.
  void resolve_world(std::uint32_t transform) const noexcept;

  // f2548: update map binding, sample local XY, and apply the selected-view offset.
  void sample_local_position(std::uint32_t destination, std::uint32_t transform) const noexcept;

 private:
  std::uint32_t map_for_reference(std::uint32_t entity) const noexcept;
  void rebind_map(std::uint32_t transform, std::uint32_t temporary) const noexcept;
  void replace_map_reference(std::uint32_t binding, std::uint32_t desired_map,
                             std::uint32_t temporary) const noexcept;

  core::LinearMemory memory_;
  core::ScalarClock clock_;
  TransformTrigonometry trigonometry_;
  // Shared mutable WASM global 0.
  std::uint32_t& stack_pointer_;
};

}  // namespace florr::client::world

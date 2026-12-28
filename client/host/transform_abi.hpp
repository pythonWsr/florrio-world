#pragma once

#include "host/linear_memory.hpp"
#include "core/scalar_animation.hpp"
#include "world/transform.hpp"

#include <cstdint>

namespace florr::client::host {

class TransformBinding {
 public:
  TransformBinding(core::LinearMemory memory, core::ScalarClock clock) noexcept
      : memory_(memory), clock_(clock) {}

  world::TransformPoint sample_local_position(std::uint32_t transform) const noexcept;
  world::TransformPose update_world(std::uint32_t transform) const noexcept;
  world::TransformPose resolve_world(std::uint32_t transform) const noexcept;

 private:
  std::uint32_t map_for_reference(std::uint32_t entity) const noexcept;
  void replace_map_reference(std::uint32_t binding,
                             std::uint32_t desired_map) const noexcept;
  world::TransformPose cached_world(std::uint32_t transform) const noexcept;

  core::LinearMemory memory_;
  core::ScalarClock clock_;
};

}  // namespace florr::client::host

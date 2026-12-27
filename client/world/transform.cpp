#include "world/transform.hpp"

#include <bit>
#include <cmath>

namespace florr::client::world {

std::uint32_t TransformResolver::map_for_reference(std::uint32_t entity) const noexcept {
  const auto handle = memory_.load<std::uint32_t>(entity, 28);
  const auto folded = (handle & 32767) ^ (handle >> 15);
  auto hash = static_cast<std::uint64_t>(folded) * 3432918353;
  hash ^= hash >> 32;
  const auto fingerprint = (hash & 127) * 0x0101010101010101ull;
  auto probe = static_cast<std::uint32_t>(hash) >> 7;

  const auto world = memory_.load<std::uint32_t>(entity);
  const auto values = memory_.load<std::uint32_t>(world, 500);
  const auto mask = memory_.load<std::uint32_t>(world, 508);
  const auto controls = memory_.load<std::uint32_t>(world, 496);
  std::uint32_t distance = 0;
  for (;;) {
    const auto group = probe & mask;
    const auto difference = memory_.load<std::uint64_t>(controls + group) ^ fingerprint;
    auto matches = (~difference & (difference - 0x0101010101010101ull)) &
                   0x8080808080808080ull;
    while (matches) {
      const auto byte = static_cast<std::uint32_t>(std::countr_zero(matches)) >> 3;
      const auto slot = values + (((group + byte) & mask) << 3);
      if (memory_.load<std::uint32_t>(slot) == handle) {
        return memory_.load<std::uint32_t>(slot, 4);
      }
      matches &= matches - 1;
    }
    // The original lookup assumes the reference is registered and has no miss exit.
    distance += 8;
    probe = group + distance;
  }
}

void TransformResolver::replace_map_reference(
    std::uint32_t binding, std::uint32_t desired_map,
    std::uint32_t temporary) const noexcept {
  // Intrusive reference nodes contain target +0, next +4, and previous +8.
  std::uint32_t next;
  std::uint32_t previous_slot;
  if (desired_map) {
    const auto owner = memory_.load<std::uint32_t>(desired_map);
    memory_.store<std::uint32_t>(temporary, 0, 0);
    memory_.store<std::uint32_t>(temporary, 8, temporary);
    if (owner) {
      memory_.store<std::uint32_t>(temporary, 0, memory_.load<std::uint32_t>(owner, 4));
      next = owner + 4;
      previous_slot = owner + 12;
      const auto previous = memory_.load<std::uint32_t>(previous_slot);
      memory_.store<std::uint32_t>(temporary, 8, previous);
      memory_.store<std::uint32_t>(previous + 4, 0, temporary);
    } else {
      next = temporary;
      previous_slot = temporary + 8;
    }
  } else {
    memory_.store<std::uint32_t>(temporary, 0, 0);
    next = temporary;
    previous_slot = temporary + 8;
    memory_.store<std::uint32_t>(temporary + 8, 0, temporary);
  }
  memory_.store<std::uint32_t>(temporary, 4, next);
  memory_.store<std::uint32_t>(previous_slot, 0, temporary);

  if (temporary == binding) {
    previous_slot = memory_.load<std::uint32_t>(temporary, 8);
  } else {
    next = memory_.load<std::uint32_t>(binding, 4);
    memory_.store<std::uint32_t>(next, 8, memory_.load<std::uint32_t>(binding, 8));
    memory_.store<std::uint32_t>(memory_.load<std::uint32_t>(binding, 8), 4, next);
    memory_.store<std::uint32_t>(binding, 0, 0);
    memory_.store<std::uint32_t>(binding, 8, binding);
    memory_.store<std::uint32_t>(binding, 4, binding);

    next = memory_.load<std::uint32_t>(temporary, 4);
    memory_.store<std::uint32_t>(binding, 0, memory_.load<std::uint32_t>(temporary));
    if (next == temporary) {
      memory_.store<std::uint32_t>(binding, 4, binding);
      previous_slot = binding + 8;
    } else {
      memory_.store<std::uint32_t>(binding, 4, next);
      memory_.store<std::uint32_t>(binding, 8,
                                   memory_.load<std::uint32_t>(temporary, 8));
      memory_.store<std::uint32_t>(next, 8, binding);
      previous_slot = memory_.load<std::uint32_t>(temporary, 8) + 4;
    }
    memory_.store<std::uint32_t>(previous_slot, 0, binding);
    memory_.store<std::uint32_t>(temporary, 0, 0);
    memory_.store<std::uint32_t>(temporary, 8, temporary);
    memory_.store<std::uint32_t>(temporary, 4, temporary);
    next = temporary;
    previous_slot = temporary;
  }
  memory_.store<std::uint32_t>(next, 8, previous_slot);
  memory_.store<std::uint32_t>(memory_.load<std::uint32_t>(temporary, 8), 4, next);
}

void TransformResolver::rebind_map(
    std::uint32_t transform, std::uint32_t temporary) const noexcept {
  const auto world = memory_.load<std::uint32_t>(memory_.load<std::uint32_t>(transform));
  std::uint32_t desired_map = 0;
  std::uint32_t reference;
  if (memory_.load<std::uint32_t>(world, 520)) {
    desired_map = memory_.load<std::uint32_t>(memory_.load<std::uint32_t>(world, 528));
    reference = memory_.load<std::uint32_t>(transform, 292);
    if (!reference && !desired_map) return;
  } else {
    reference = memory_.load<std::uint32_t>(transform, 292);
    if (!reference) return;
  }

  if (reference) {
    const auto current_map = memory_.load<std::uint8_t>(reference, 58) & 4
                                 ? map_for_reference(reference)
                                 : 0;
    if (current_map == desired_map) return;
  }
  replace_map_reference(transform + 292, desired_map, temporary);
  core::snap_pending_transform(memory_, transform, clock_);
}

void TransformResolver::sample_local_position(
    std::uint32_t destination, std::uint32_t transform) const noexcept {
  const auto temporary = stack_pointer_ - 16;
  stack_pointer_ = temporary;
  rebind_map(transform, temporary);
  double x = core::interpolate_scalar_at(memory_, transform, 64, clock_);
  double y = core::interpolate_scalar_at(memory_, transform, 96, clock_);

  const auto entity = memory_.load<std::uint32_t>(transform);
  const auto world = memory_.load<std::uint32_t>(entity);
  if (memory_.load<std::uint32_t>(world, 576)) {
    const auto selected = memory_.load<std::uint32_t>(memory_.load<std::uint32_t>(world, 584));
    if (selected && entity == memory_.load<std::uint32_t>(selected, 12)) {
      const auto view_root = memory_.load<std::uint32_t>(world, 1388);
      y += static_cast<double>(memory_.load<float>(view_root + 26884));
      x += static_cast<double>(memory_.load<float>(view_root + 26880));
    }
  }
  memory_.store<double>(destination, 8, y);
  memory_.store<double>(destination, 0, x);
  stack_pointer_ = temporary + 16;
}

void TransformResolver::resolve_world(std::uint32_t transform) const noexcept {
  const auto temporary = stack_pointer_ - 16;
  stack_pointer_ = temporary;
  memory_.store<std::uint8_t>(transform, 352, 1);

  double parent_angle = 0.0;
  double parent_x = 0.0;
  double parent_y = 0.0;
  const auto entity = memory_.load<std::uint32_t>(transform);
  if (memory_.load<std::uint8_t>(entity, 60) & 4) {
    const auto parent = memory_.load<std::uint32_t>(entity, 136);
    if (parent) {
      const auto parent_transform = memory_.load<std::uint32_t>(parent, 84);
      if (!memory_.load<std::uint8_t>(parent_transform, 352)) resolve_world(parent_transform);
      parent_angle = memory_.load<double>(parent_transform, 376);
      parent_x = memory_.load<double>(parent_transform, 360);
      parent_y = memory_.load<double>(parent_transform, 368);
    }
  }

  sample_local_position(temporary, transform);
  const double y = memory_.load<double>(temporary, 8);
  double x = memory_.load<double>(temporary);
  double rotated_y = y;
  if (std::abs(parent_angle) >= 0x1p-52) {
    const double cosine = trigonometry_.cosine(trigonometry_.context, parent_angle);
    const double sine = trigonometry_.sine(trigonometry_.context, parent_angle);
    rotated_y = x * sine + cosine * y;
    x = x * cosine - sine * y;
  }
  memory_.store<double>(transform, 368, parent_y + rotated_y);
  memory_.store<double>(transform, 360, parent_x + x);
  const double angle = core::interpolate_angle(memory_, transform + 128, clock_);
  const double inherited = memory_.load<std::uint32_t>(transform, 384) & 1
                               ? -0.0
                               : parent_angle;
  memory_.store<double>(transform, 376,
                         inherited + static_cast<double>(static_cast<float>(angle)));
  stack_pointer_ = temporary + 16;
}

}  // namespace florr::client::world

#include "host/scalar_animation_abi.hpp"

#include <optional>

namespace florr::client::host {
namespace {

struct ScalarLayout {
  static constexpr std::uint32_t previous = 0;
  static constexpr std::uint32_t target = 8;
  static constexpr std::uint32_t timestamp = 16;
  static constexpr std::uint32_t active = 24;
};

struct FloatScalarLayout {
  static constexpr std::uint32_t target = 0;
  static constexpr std::uint32_t previous = 4;
  static constexpr std::uint32_t timestamp = 8;
  static constexpr std::uint32_t active = 16;
};

struct TransformLayout {
  static constexpr std::uint32_t x = 64;
  static constexpr std::uint32_t y = 96;
  static constexpr std::uint32_t angle = 128;
  static constexpr std::uint32_t pending_x = 160;
  static constexpr std::uint32_t pending_y = 176;
  static constexpr std::uint32_t pending_angle = 192;
  static constexpr std::uint32_t pending_active = 8;
};

core::ScalarAnimation read_scalar(core::LinearMemory memory,
                                  std::uint32_t address,
                                  std::uint32_t offset = 0) noexcept {
  return {
      .previous = memory.load<double>(address, offset + ScalarLayout::previous),
      .target = memory.load<double>(address, offset + ScalarLayout::target),
      .timestamp = memory.load<double>(address, offset + ScalarLayout::timestamp),
      .active =
          memory.load<std::uint8_t>(address, offset + ScalarLayout::active) != 0,
  };
}

void write_scalar(core::LinearMemory memory, std::uint32_t address,
                  std::uint32_t offset,
                  const core::ScalarAnimation& scalar) noexcept {
  const auto old_active =
      memory.load<std::uint8_t>(address, offset + ScalarLayout::active);
  memory.store<double>(address, offset + ScalarLayout::previous, scalar.previous);
  memory.store<double>(address, offset + ScalarLayout::target, scalar.target);
  memory.store<double>(address, offset + ScalarLayout::timestamp, scalar.timestamp);
  memory.store<std::uint8_t>(
      address, offset + ScalarLayout::active,
      scalar.active ? (old_active != 0 ? old_active : 1u) : 0u);
}

std::optional<double> read_pending(core::LinearMemory memory,
                                   std::uint32_t address,
                                   std::uint32_t offset) noexcept {
  if (!memory.load<std::uint8_t>(address,
                                 offset + TransformLayout::pending_active)) {
    return std::nullopt;
  }
  return memory.load<double>(address, offset);
}

void write_pending(core::LinearMemory memory, std::uint32_t address,
                   std::uint32_t offset,
                   const std::optional<double>& pending) noexcept {
  const auto flag_offset = offset + TransformLayout::pending_active;
  const auto old_active = memory.load<std::uint8_t>(address, flag_offset);
  if (pending) memory.store<double>(address, offset, *pending);
  memory.store<std::uint8_t>(
      address, flag_offset,
      pending ? (old_active != 0 ? old_active : 1u) : 0u);
}

}  // namespace

double interpolate_scalar(core::LinearMemory memory, std::uint32_t scalar,
                          core::ScalarClock clock) noexcept {
  return core::interpolate_scalar(read_scalar(memory, scalar), clock);
}

double interpolate_scalar_at(core::LinearMemory memory, std::uint32_t address,
                             std::uint32_t offset,
                             core::ScalarClock clock) noexcept {
  return core::interpolate_scalar(read_scalar(memory, address, offset), clock);
}

float interpolate_float_scalar(core::LinearMemory memory, std::uint32_t scalar,
                               core::ScalarClock clock) noexcept {
  const core::FloatScalarAnimation state{
      .previous = memory.load<float>(scalar, FloatScalarLayout::previous),
      .target = memory.load<float>(scalar, FloatScalarLayout::target),
      .timestamp = memory.load<double>(scalar, FloatScalarLayout::timestamp),
      .active =
          memory.load<std::uint8_t>(scalar, FloatScalarLayout::active) != 0,
  };
  return core::interpolate_float_scalar(state, clock);
}

double interpolate_angle(core::LinearMemory memory, std::uint32_t scalar,
                         core::ScalarClock clock) noexcept {
  return core::interpolate_angle(read_scalar(memory, scalar), clock);
}

core::TransformAnimation read_transform_animation(
    core::LinearMemory memory, std::uint32_t transform) noexcept {
  return {
      .x = read_scalar(memory, transform, TransformLayout::x),
      .y = read_scalar(memory, transform, TransformLayout::y),
      .angle = read_scalar(memory, transform, TransformLayout::angle),
      .pending_x = read_pending(memory, transform, TransformLayout::pending_x),
      .pending_y = read_pending(memory, transform, TransformLayout::pending_y),
      .pending_angle =
          read_pending(memory, transform, TransformLayout::pending_angle),
  };
}

void write_transform_animation(
    core::LinearMemory memory, std::uint32_t transform,
    const core::TransformAnimation& animation) noexcept {
  write_scalar(memory, transform, TransformLayout::x, animation.x);
  write_scalar(memory, transform, TransformLayout::y, animation.y);
  write_scalar(memory, transform, TransformLayout::angle, animation.angle);
  write_pending(memory, transform, TransformLayout::pending_x,
                animation.pending_x);
  write_pending(memory, transform, TransformLayout::pending_y,
                animation.pending_y);
  write_pending(memory, transform, TransformLayout::pending_angle,
                animation.pending_angle);
}

void snap_pending_transform(core::LinearMemory memory, std::uint32_t transform,
                            core::ScalarClock clock) noexcept {
  auto animation = read_transform_animation(memory, transform);
  core::snap_pending_transform(animation, clock);
  write_transform_animation(memory, transform, animation);
}

}  // namespace florr::client::host

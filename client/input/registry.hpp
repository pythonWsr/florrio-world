#pragma once

#include "input/rectangle.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace florr::client::input {

struct InputTargetId {
  std::uint32_t value{};

  bool operator==(const InputTargetId&) const = default;
};

struct InputGeneration {
  std::uint32_t value{};

  bool operator==(const InputGeneration&) const = default;
};

struct PointerFrame {
  Point position{};
  bool primary_down{};
  bool primary_pressed{};
  bool primary_released{};
  bool secondary_pressed{};
};

struct PointerTargetState {
  InputGeneration generation{};
  bool primary_down{};
  bool primary_pressed{};
  bool primary_released{};
  bool secondary_pressed{};
  bool hovered{};
};

struct ScreenClip {
  float left{};
  float top{};
  float right{};
  float bottom{};
};

struct PointerTarget {
  InputTargetId id{};
  Rectangle region{};
  // A screen-space scissor for axis-aligned scroll content, not a path clip.
  std::optional<ScreenClip> clip{};
  bool retain_capture{};
  PointerTargetState pointer{};
  void* departure_context{};
  void (*on_departure)(void* context, PointerTarget& target) noexcept{};
};

// Targets are caller-owned. Forget them before moving or destroying them;
// reset releases every registry reference without changing target state.
// This is the rectangular mouse-routing part of f426/f1925, not its touch,
// focus, cursor, arbitrary clipping-path or host-event callback machinery.
class InputRegistry {
 public:
  void reset() noexcept;
  void register_target(PointerTarget& target, const Rectangle& region);
  void clear_registrations() noexcept;
  void forget_target(PointerTarget& target) noexcept;

  [[nodiscard]] std::size_t registration_count() const noexcept;
  [[nodiscard]] std::span<PointerTarget* const>
  previous_registrations() const noexcept;
  [[nodiscard]] std::optional<InputTargetId> selected_target() const noexcept;
  [[nodiscard]] InputGeneration generation() const noexcept;

  // Explicit-generation routing does not consume registrations or advance the
  // owned frame generation. During a departure callback it is rejected.
  std::optional<InputTargetId> dispatch_pointer(
      const PointerFrame& frame, InputGeneration generation) noexcept;

  // Advance the generation, route the registered frame, notify departures,
  // then preserve its ordered registrations and clear the next-frame list.
  // Hooks run before that commit; their registrations enter the preserved
  // list without being routed retroactively. Distinct departed targets are
  // notified once, in their previous-registration order.
  // Forget/reset cancel queued hooks; nested frame dispatch returns nullopt.
  std::optional<InputGeneration> dispatch_frame(
      const PointerFrame& frame) noexcept;

 private:
  std::optional<InputTargetId> route_pointer(
      const PointerFrame& frame, InputGeneration generation) noexcept;
  void prepare_departures();

  std::vector<PointerTarget*> registrations_;
  std::vector<PointerTarget*> previous_;
  std::vector<PointerTarget*> membership_;
  std::vector<PointerTarget*> departures_;
  PointerTarget* selected_{};
  InputGeneration generation_{1};
  bool dispatching_frame_{};
};

}  // namespace florr::client::input

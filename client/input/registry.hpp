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

struct FocusFrame {
  bool desktop_pointer{true};
  bool dismiss_pressed{};
  bool activation_pressed{};
  bool activation_held{};
};

enum class TouchPhase : std::uint8_t { begin, end, move };

struct TouchIdentifier {
  std::int64_t value{};

  bool operator==(const TouchIdentifier&) const = default;
};

struct TouchEvent {
  TouchPhase phase{};
  TouchIdentifier identifier{};
  Point position{};
};

struct TouchPoint {
  TouchIdentifier identifier{};
  Point position{};
  Point previous{};
  bool newly_started{};
};

enum class CursorStyle : std::uint8_t { default_cursor, pointer, text };

struct PointerTargetState {
  InputGeneration generation{};
  bool primary_down{};
  bool primary_pressed{};
  bool primary_released{};
  bool secondary_pressed{};
  bool hovered{};
  bool keyboard_down{};
  bool keyboard_pressed{};
  std::uint32_t active_touches{};
  std::uint32_t released_touches{};
  std::vector<TouchIdentifier> gesture_touches{};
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
  bool gesture_target{};
  bool accepts_wheel{};
  bool accepts_focus{};
  CursorStyle cursor{CursorStyle::default_cursor};
  PointerTargetState pointer{};
  void* departure_context{};
  void (*on_departure)(void* context, PointerTarget& target) noexcept{};
};

struct TouchContact {
  TouchPoint point{};
  PointerTarget* click_target{};
  PointerTarget* gesture_target{};
};

// Targets are caller-owned. Forget them before moving or destroying them;
// reset cancels touch ownership and releases every registry reference.
// A gesture-capable target also participates in ordinary button/mouse routing.
// Click and gesture owners may be the same target or different targets.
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
  [[nodiscard]] const PointerTarget* wheel_target() const noexcept;
  [[nodiscard]] const PointerTarget* focused_target() const noexcept;
  void focus_target(PointerTarget* target) noexcept;
  void advance_focus() noexcept;
  [[nodiscard]] InputGeneration generation() const noexcept;
  [[nodiscard]] CursorStyle cursor() const noexcept;
  [[nodiscard]] std::size_t active_touch_count() const noexcept;
  [[nodiscard]] std::span<const TouchContact> touch_contacts() const noexcept;
  [[nodiscard]] const TouchPoint* touch_point(
      TouchIdentifier identifier) const noexcept;

  // Explicit-generation routing does not consume registrations or advance the
  // owned frame generation. During a departure callback it is rejected.
  std::optional<InputTargetId> dispatch_pointer(
      const PointerFrame& frame, InputGeneration generation,
      FocusFrame focus = {}) noexcept;

  // Advance the generation, route the registered frame, notify departures,
  // then preserve its ordered registrations and clear the next-frame list.
  // Hooks run before that commit; their registrations enter the preserved
  // list without being routed retroactively. Distinct departed targets are
  // notified once, in their previous-registration order.
  // Forget/reset cancel queued hooks; nested frame dispatch returns nullopt.
  std::optional<InputGeneration> dispatch_frame(
      const PointerFrame& frame,
      std::span<const TouchEvent> touches = {}, FocusFrame focus = {}) noexcept;

 private:
  std::optional<InputTargetId> route_pointer(
      const PointerFrame& frame, InputGeneration generation) noexcept;
  void route_touches(std::span<const TouchEvent> events);
  void route_focus(const PointerFrame& frame, InputGeneration generation,
                   FocusFrame focus) noexcept;
  void reset_touch_frame_flags() noexcept;
  void detach_touches(PointerTarget& target) noexcept;
  void prepare_departures();

  std::vector<PointerTarget*> registrations_;
  std::vector<PointerTarget*> previous_;
  std::vector<PointerTarget*> membership_;
  std::vector<PointerTarget*> departures_;
  std::vector<TouchContact> contacts_;
  PointerTarget* selected_{};
  PointerTarget* wheel_target_{};
  PointerTarget* focused_{};
  InputGeneration generation_{1};
  bool dispatching_frame_{};
};

}  // namespace florr::client::input

#include "input/registry.hpp"

#include <cassert>
#include <initializer_list>
#include <limits>
#include <vector>

namespace {

using namespace florr::client::input;

Rectangle box(float x, float y, float width = 25.0f, float height = 25.0f) {
  return rectangle({1, 0, 0, 1, x, y}, -width / 2.0f, -height / 2.0f,
                   width, height);
}

struct DepartureLog {
  InputRegistry* registry{};
  PointerTarget* replacement{};
  std::vector<InputTargetId> ids;
  bool nested_rejected{};
};

void record_departure(void* context, PointerTarget& target) noexcept {
  auto& log = *static_cast<DepartureLog*>(context);
  log.ids.push_back(target.id);
  if (log.registry == nullptr) return;
  log.nested_rejected =
      !log.registry->dispatch_frame({.position = {999.0f, 999.0f}});
  if (log.replacement != nullptr)
    log.registry->register_target(*log.replacement, box(30.0f, 30.0f));
  log.registry->forget_target(target);
}

void append_order_and_geometry() {
  InputRegistry registry;
  PointerTarget lower{.id = {1}};
  PointerTarget upper{.id = {2}};
  registry.register_target(lower, box(10.0f, 20.0f));
  registry.register_target(upper, box(10.0f, 20.0f));
  assert(registry.registration_count() == 2);
  assert(!registry.selected_target());
  assert(registry.dispatch_pointer({.position = {10.0f, 20.0f}}, {7}) ==
         InputTargetId{2});
  assert(!lower.pointer.hovered && upper.pointer.hovered);
  assert(lower.pointer.generation == InputGeneration{7});
  assert(upper.pointer.generation == InputGeneration{7});

  registry.clear_registrations();
  registry.register_target(upper, box(10.0f, 20.0f));
  registry.register_target(lower, box(100.0f, 200.0f));
  assert(registry.dispatch_pointer({.position = {10.0f, 20.0f}}, {8}) ==
         InputTargetId{2});
  assert(registry.dispatch_pointer({.position = {100.0f, 200.0f}}, {9}) ==
         InputTargetId{1});
  assert(lower.pointer.hovered && !upper.pointer.hovered);
  assert(registry.dispatch_pointer({.position = {112.5f, 200.0f}}, {10}) ==
         InputTargetId{1});
  assert(!registry.dispatch_pointer({.position = {112.5001f, 200.0f}}, {11}));
  assert(!lower.pointer.hovered && !upper.pointer.hovered);

  const auto transformed =
      rectangle({0, 1, -1, 0, 50, 75}, -5.0f, -10.0f, 10.0f, 20.0f);
  registry.clear_registrations();
  registry.register_target(lower, transformed);
  assert(registry.dispatch_pointer({.position = {50.0f, 75.0f}}, {12}) ==
         InputTargetId{1});
  assert(!registry.dispatch_pointer(
      {.position = {std::numeric_limits<float>::quiet_NaN(), 75.0f}}, {13}));
}

void pointer_edges() {
  InputRegistry registry;
  PointerTarget target{.id = {4}};
  registry.register_target(target, box(0.0f, 0.0f));
  assert(registry.dispatch_pointer(
             {.position = {},
              .primary_down = true,
              .primary_pressed = true},
             {1}) == InputTargetId{4});
  assert(target.pointer.primary_down && target.pointer.primary_pressed);
  assert(!target.pointer.primary_released && !target.pointer.secondary_pressed);
  assert(target.pointer.hovered);

  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .secondary_pressed = true}, {2});
  assert(target.pointer.primary_down && !target.pointer.primary_pressed);
  assert(target.pointer.secondary_pressed && !target.pointer.primary_released);
  registry.dispatch_pointer(
      {.position = {}, .primary_released = true}, {3});
  assert(!target.pointer.primary_down && !target.pointer.primary_pressed);
  assert(target.pointer.primary_released && !target.pointer.secondary_pressed);
  registry.dispatch_pointer({.position = {}}, {4});
  assert(!target.pointer.primary_down && !target.pointer.primary_released);

  registry.dispatch_pointer(
      {.position = {}, .primary_pressed = true, .primary_released = true}, {5});
  assert(!target.pointer.primary_down && !target.pointer.primary_pressed);
  assert(target.pointer.primary_released);
  registry.dispatch_pointer({.position = {}, .primary_pressed = true}, {6});
  assert(!target.pointer.primary_down && !target.pointer.primary_pressed);
  assert(!target.pointer.primary_released);
}

void touches(InputRegistry& registry,
             std::initializer_list<TouchEvent> events) {
  assert(registry.dispatch_frame(
      {.position = {999, 999}}, {events.begin(), events.size()}));
}

void independent_touch_ownership() {
  InputRegistry registry;
  PointerTarget target{.id = {6}};
  PointerTarget other{.id = {7}};
  const auto register_both = [&] {
    registry.register_target(target, box(0, 0));
    registry.register_target(other, box(100, 100));
  };
  register_both();
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}},
                     {TouchPhase::begin, {-7}, {100, 100}},
                     {TouchPhase::begin, {3}, {0, 0}}});
  assert(target.pointer.active_touches == 2);
  assert(other.pointer.active_touches == 1);
  assert(target.pointer.released_touches == 0);
  assert(!registry.selected_target());
  assert(!target.pointer.hovered && !other.pointer.hovered);
  assert(!target.pointer.primary_down && !other.pointer.primary_pressed);
  assert(registry.active_touch_count() == 3);

  register_both();
  touches(registry, {{TouchPhase::end, {1}, {0, 0}}});
  assert(target.pointer.active_touches == 1);
  assert(target.pointer.released_touches == 1);
  assert(other.pointer.active_touches == 1);
  assert(other.pointer.released_touches == 0);
  register_both();
  touches(registry, {{TouchPhase::end, {-7}, {0, 0}}});
  assert(target.pointer.active_touches == 1);
  assert(target.pointer.released_touches == 0);
  assert(other.pointer.active_touches == 0);
  assert(other.pointer.released_touches == 0);

  register_both();
  touches(registry, {{TouchPhase::move, {3}, {100, 100}}});
  assert(target.pointer.active_touches == 1);
  register_both();
  touches(registry, {{TouchPhase::move, {3}, {0, 0}},
                     {TouchPhase::end, {3}, {0, 0}}});
  assert(target.pointer.active_touches == 0);
  assert(target.pointer.released_touches == 1);
  assert(registry.active_touch_count() == 0);
  register_both();
  touches(registry, {});
  assert(target.pointer.released_touches == 0);
}

void touch_order_fast_taps_and_current_geometry() {
  InputRegistry registry;
  PointerTarget lower{.id = {8}};
  PointerTarget upper{.id = {9}};
  registry.register_target(lower, box(0, 0));
  registry.register_target(upper, box(0, 0));
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}},
                     {TouchPhase::end, {1}, {0, 0}},
                     {TouchPhase::begin, {2}, {0, 0}},
                     {TouchPhase::end, {2}, {0, 0}},
                     {TouchPhase::end, {999}, {0, 0}}});
  assert(lower.pointer.active_touches == 0);
  assert(lower.pointer.released_touches == 0);
  assert(upper.pointer.active_touches == 0);
  assert(upper.pointer.released_touches == 2);

  registry.register_target(upper, box(0, 0));
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}}});
  registry.register_target(upper, box(100, 100));
  touches(registry, {{TouchPhase::end, {1}, {100, 100}}});
  assert(upper.pointer.released_touches == 1);
  registry.register_target(upper, box(100, 100));
  touches(registry, {{TouchPhase::begin, {1}, {100, 100}}});
  registry.register_target(upper, box(0, 0));
  touches(registry, {{TouchPhase::end, {1}, {100, 100}}});
  assert(upper.pointer.released_touches == 0);

  upper.clip = ScreenClip{0, 0, 0, 0};
  registry.register_target(upper, box(0, 0));
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}},
                     {TouchPhase::end, {1}, {0, 0}}});
  assert(registry.active_touch_count() == 0);
}

void independent_click_and_gesture_ownership() {
  InputRegistry registry;
  PointerTarget back{.id = {11}, .gesture_target = true};
  PointerTarget front{.id = {12}};
  registry.register_target(back, box(0, 0, 100, 100));
  registry.register_target(front, box(0, 0, 100, 100));

  touches(registry, {{TouchPhase::begin, {52}, {10, 10}},
                     {TouchPhase::begin, {53}, {20, 20}}});
  assert(front.pointer.active_touches == 2);
  assert(front.pointer.released_touches == 0);
  assert(back.pointer.active_touches == 0);
  assert(back.pointer.gesture_touches.size() == 2);
  assert(back.pointer.gesture_touches[0] == TouchIdentifier{52});
  assert(registry.touch_point({52})->position.x == 10.0f);
  assert(registry.touch_point({52})->previous.y == 10.0f);
  assert(registry.touch_point({52})->newly_started);

  registry.register_target(back, box(0, 0, 100, 100));
  registry.register_target(front, box(0, 0, 100, 100));
  touches(registry, {{TouchPhase::move, {53}, {200, 200}}});
  assert(back.pointer.gesture_touches.size() == 2);
  assert(registry.touch_point({53})->position.x == 200.0f);
  assert(registry.touch_point({53})->previous.x == 20.0f);
  assert(!registry.touch_point({53})->newly_started);

  registry.register_target(back, box(0, 0, 100, 100));
  registry.register_target(front, box(0, 0, 100, 100));
  touches(registry, {{TouchPhase::end, {53}, {200, 200}}});
  assert(front.pointer.active_touches == 1);
  assert(front.pointer.released_touches == 0);
  assert(back.pointer.gesture_touches.size() == 1);
  assert(back.pointer.gesture_touches[0] == TouchIdentifier{52});
  assert(!registry.touch_point({53}));

  registry.register_target(back, box(0, 0, 100, 100));
  registry.register_target(front, box(0, 0, 100, 100));
  touches(registry, {{TouchPhase::end, {52}, {10, 10}}});
  assert(front.pointer.active_touches == 0);
  assert(front.pointer.released_touches == 1);
  assert(back.pointer.gesture_touches.empty());
  assert(registry.active_touch_count() == 0);
}

void gesture_owner_forget_clears_points_but_keeps_contact() {
  InputRegistry registry;
  PointerTarget gesture{.id = {13}, .gesture_target = true};
  registry.register_target(gesture, box(0, 0));
  touches(registry, {{TouchPhase::begin, {54}, {0, 0}}});
  assert(registry.active_touch_count() == 1);
  assert(gesture.pointer.gesture_touches.size() == 1);

  registry.forget_target(gesture);
  assert(gesture.pointer.gesture_touches.empty());
  assert(registry.active_touch_count() == 1);
  touches(registry, {{TouchPhase::end, {54}, {0, 0}}});
  assert(registry.active_touch_count() == 0);
}

void gesture_target_click_mouse_and_frame_history() {
  InputRegistry registry;
  PointerTarget gesture{.id = {14}, .gesture_target = true};
  registry.register_target(gesture, box(0, 0, 100, 100));
  assert(registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {1}) ==
         gesture.id);
  assert(gesture.pointer.primary_pressed && gesture.pointer.hovered);
  touches(registry, {{TouchPhase::begin, {55}, {0, 0}},
                     {TouchPhase::move, {55}, {5, 5}},
                     {TouchPhase::move, {55}, {10, 10}}});
  assert(gesture.pointer.active_touches == 1);
  assert(gesture.pointer.gesture_touches.size() == 1);
  auto point = *registry.touch_point({55});
  assert(point.position.x == 10 && point.previous.x == 0 && point.newly_started);
  const auto contacts = registry.touch_contacts();
  assert(contacts.size() == 1 && contacts[0].click_target == &gesture &&
         contacts[0].gesture_target == &gesture);

  registry.register_target(gesture, box(0, 0, 100, 100));
  touches(registry, {{TouchPhase::move, {55}, {15, 15}},
                     {TouchPhase::move, {55}, {20, 20}}});
  point = *registry.touch_point({55});
  assert(point.position.x == 20 && point.previous.x == 10 && !point.newly_started);
  registry.register_target(gesture, box(0, 0, 100, 100));
  touches(registry, {});
  point = *registry.touch_point({55});
  assert(point.position.x == 20 && point.previous.x == 20 && !point.newly_started);
  registry.reset();
  assert(gesture.pointer.gesture_touches.empty());
  assert(gesture.pointer.active_touches == 0);
}

void touch_departure_forget_and_reset() {
  InputRegistry registry;
  PointerTarget target{.id = {10}};
  registry.register_target(target, box(0, 0));
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}}});
  const auto generation = target.pointer.generation;
  touches(registry, {});
  assert(target.pointer.generation == generation);
  assert(target.pointer.active_touches == 1);
  touches(registry, {{TouchPhase::end, {1}, {0, 0}}});
  assert(target.pointer.released_touches == 1);
  assert(target.pointer.generation != registry.generation());
  registry.register_target(target, box(0, 0));
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}}});
  assert(target.pointer.released_touches == 0);
  registry.forget_target(target);
  assert(target.pointer.active_touches == 0);
  assert(registry.active_touch_count() == 1);
  registry.register_target(target, box(0, 0));
  touches(registry, {{TouchPhase::end, {1}, {0, 0}}});
  assert(target.pointer.released_touches == 0);
  touches(registry, {{TouchPhase::begin, {1}, {0, 0}}});
  assert(registry.active_touch_count() == 0);
  registry.register_target(target, box(0, 0));
  touches(registry, {{TouchPhase::begin, {2}, {0, 0}}});
  registry.reset();
  assert(target.pointer.active_touches == 0);
  assert(registry.active_touch_count() == 0);
}

void per_target_cursor() {
  InputRegistry registry;
  PointerTarget background{.id = {1}};
  PointerTarget button{.id = {2}, .cursor = CursorStyle::pointer};
  PointerTarget text{.id = {3}, .cursor = CursorStyle::text};
  registry.register_target(background, box(0, 0, 100, 100));
  registry.register_target(button, box(0, 0, 50, 50));
  registry.register_target(text, box(0, 0, 10, 10));
  assert(registry.cursor() == CursorStyle::default_cursor);
  registry.dispatch_pointer({.position = {0, 0}}, {1});
  assert(registry.cursor() == CursorStyle::text);
  registry.dispatch_pointer({.position = {20, 20}}, {2});
  assert(registry.cursor() == CursorStyle::pointer);
  registry.dispatch_pointer({.position = {40, 40}}, {3});
  assert(registry.cursor() == CursorStyle::default_cursor);
  registry.dispatch_pointer({.position = {100, 100}}, {4});
  assert(registry.cursor() == CursorStyle::default_cursor);
}

void independent_wheel_recipient() {
  InputRegistry registry;
  PointerTarget back{.id = {40}, .accepts_wheel = true};
  PointerTarget front{.id = {41}, .gesture_target = true,
                      .accepts_wheel = true};
  PointerTarget button{.id = {42}};
  const auto region = box(0, 0, 100, 100);
  registry.register_target(back, region);
  registry.register_target(front, region);
  registry.register_target(button, region);
  assert(!registry.wheel_target());
  assert(registry.dispatch_pointer({.position = {}}, {1}) == button.id);
  assert(registry.wheel_target() == &front);
  assert(!front.pointer.hovered && button.pointer.hovered);
  assert(back.pointer.gesture_touches.empty());

  registry.clear_registrations();
  registry.register_target(front, region);
  registry.register_target(back, region);
  registry.register_target(button, region);
  registry.dispatch_pointer({.position = {}}, {2});
  assert(registry.wheel_target() == &back);
  assert(!back.gesture_target && !button.accepts_wheel);
  registry.dispatch_pointer({.position = {50, 50}}, {3});
  assert(registry.wheel_target() == &back);
  registry.dispatch_pointer({.position = {50.01f, 50}}, {4});
  assert(!registry.wheel_target());

  back.clip = ScreenClip{-10, -10, 10, 10};
  registry.clear_registrations();
  registry.register_target(back, region);
  registry.dispatch_pointer({.position = {11, 0}}, {5});
  assert(!registry.wheel_target());
  registry.dispatch_pointer({.position = {10, 0}}, {6});
  assert(registry.wheel_target() == &back);
  registry.forget_target(back);
  assert(!registry.wheel_target());
  registry.register_target(front, region);
  registry.dispatch_pointer({.position = {}}, {7});
  assert(registry.wheel_target() == &front);
  registry.reset();
  assert(!registry.wheel_target());
  registry.dispatch_pointer({.position = {}}, {8});
  assert(!registry.wheel_target());
}

void wheel_recipient_does_not_follow_mouse_capture() {
  InputRegistry registry;
  PointerTarget captured{.id = {43}, .retain_capture = true,
                         .accepts_wheel = true};
  PointerTarget other{.id = {44}, .accepts_wheel = true};
  registry.register_target(captured, box(0, 0));
  registry.register_target(other, box(100, 100));
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {10});
  assert(registry.wheel_target() == &captured);
  assert(registry.dispatch_pointer(
      {.position = {100, 100}, .primary_down = true}, {10}) == captured.id);
  assert(registry.wheel_target() == &other);
  registry.clear_registrations();
  assert(registry.dispatch_pointer(
      {.position = {100, 100}, .primary_down = true}, {10}) == captured.id);
  assert(!registry.wheel_target());
  registry.forget_target(captured);
}

void non_text_focus_keyboard_and_lifetime() {
  InputRegistry registry;
  PointerTarget left{.id = {45}, .accepts_focus = true};
  PointerTarget right{.id = {46}, .accepts_focus = true};
  PointerTarget ordinary{.id = {47}};
  const auto register_all = [&] {
    registry.register_target(left, box(0, 0));
    registry.register_target(ordinary, box(50, 50));
    registry.register_target(right, box(100, 100));
  };
  const auto frame = [&](PointerFrame pointer = {}, FocusFrame focus = {}) {
    register_all();
    registry.dispatch_frame(pointer, {}, focus);
  };
  frame({.position = {0, 0}});
  assert(!registry.focused_target());
  frame({.position = {0, 0}, .primary_down = true, .primary_pressed = true});
  assert(registry.focused_target() == &left);
  assert(!left.pointer.keyboard_down);
  frame({}, {.activation_pressed = true, .activation_held = true});
  assert(left.pointer.keyboard_down && left.pointer.keyboard_pressed);
  frame({}, {.activation_held = true});
  assert(left.pointer.keyboard_down && !left.pointer.keyboard_pressed);
  frame({}, {.activation_pressed = true});
  assert(!left.pointer.keyboard_down && left.pointer.keyboard_pressed);
  frame({.position = {100, 100}, .primary_down = true, .primary_pressed = true},
        {.desktop_pointer = false});
  assert(registry.focused_target() == &left);
  frame({.position = {100, 100}, .primary_down = true, .primary_pressed = true},
        {.dismiss_pressed = true});
  assert(registry.focused_target() == &right);
  registry.advance_focus();
  assert(registry.focused_target() == &left);
  registry.advance_focus();
  assert(registry.focused_target() == &right);
  frame({.position = {50, 50}, .primary_down = true, .primary_pressed = true});
  assert(!registry.focused_target());
  registry.focus_target(&left);
  registry.register_target(right, box(100, 100));
  registry.dispatch_frame({}, {}, {.activation_held = true});
  assert(!registry.focused_target() && !left.pointer.keyboard_down);
  registry.focus_target(&right);
  registry.forget_target(right);
  assert(!registry.focused_target());
  frame({.position = {0, 0}, .primary_down = true, .primary_pressed = true});
  registry.reset();
  assert(!registry.focused_target());
}

void uncaptured_drag_cancels() {
  InputRegistry registry;
  PointerTarget target{.id = {8}};
  registry.register_target(target, box(0.0f, 0.0f));
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {1});
  assert(target.pointer.primary_down);
  assert(!registry.dispatch_pointer(
      {.position = {100.0f, 100.0f}, .primary_down = true}, {2}));
  assert(!target.pointer.primary_down && !target.pointer.hovered);
  assert(!target.pointer.primary_pressed && !target.pointer.primary_released);
  assert(registry.dispatch_pointer(
             {.position = {}, .primary_released = true}, {3}) ==
         InputTargetId{8});
  assert(target.pointer.hovered && !target.pointer.primary_released);
}

void explicit_capture_generation() {
  InputRegistry registry;
  PointerTarget captured{.id = {10}, .retain_capture = true};
  PointerTarget other{.id = {11}};
  registry.register_target(captured, box(0.0f, 0.0f));
  registry.register_target(other, box(100.0f, 100.0f));
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {10});
  assert(registry.dispatch_pointer(
             {.position = {100.0f, 100.0f}, .primary_down = true}, {10}) ==
         InputTargetId{10});
  assert(captured.pointer.hovered && captured.pointer.primary_down);
  assert(!captured.pointer.primary_pressed && !other.pointer.hovered);
  assert(registry.dispatch_pointer(
             {.position = {100.0f, 100.0f}, .primary_down = true}, {11}) ==
         InputTargetId{11});
  assert(!captured.pointer.hovered && !captured.pointer.primary_down);

  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {12});
  assert(registry.dispatch_pointer(
             {.position = {100.0f, 100.0f}, .primary_released = true}, {20}) ==
         InputTargetId{10});
  assert(captured.pointer.primary_released && captured.pointer.hovered);
  assert(captured.pointer.generation == InputGeneration{20});
  assert(!captured.pointer.primary_down && !other.pointer.hovered);
  assert(registry.dispatch_pointer({.position = {100.0f, 100.0f}}, {21}) ==
         InputTargetId{11});
}

void registration_lifecycle() {
  InputRegistry registry;
  PointerTarget target{.id = {0xffffffffu}, .retain_capture = true};
  const InputGeneration generation{0xffffffffu};
  registry.register_target(target, box(0.0f, 0.0f));
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true},
      generation);
  registry.clear_registrations();
  assert(registry.registration_count() == 0);
  assert(registry.dispatch_pointer(
             {.position = {100.0f, 100.0f}, .primary_down = true},
             generation) == target.id);
  assert(target.pointer.hovered && target.pointer.primary_down);
  registry.forget_target(target);
  assert(!registry.selected_target());
  assert(!registry.dispatch_pointer(
      {.position = {}, .primary_released = true}, {0}));

  registry.register_target(target, box(0.0f, 0.0f));
  registry.register_target(target, box(20.0f, 20.0f));
  assert(registry.registration_count() == 2);
  assert(registry.dispatch_pointer({.position = {20.0f, 20.0f}}, {0}) ==
         target.id);
  assert(target.pointer.generation == InputGeneration{0});
  registry.forget_target(target);
  assert(registry.registration_count() == 0);
  assert(!registry.selected_target());
  registry.register_target(target, box(0.0f, 0.0f));
  registry.reset();
  assert(registry.registration_count() == 0);
  assert(!registry.selected_target());
}

void frame_membership_and_departure() {
  InputRegistry registry;
  PointerTarget departed{.id = {20}};
  PointerTarget retained{.id = {21}};
  PointerTarget replacement{.id = {22}};
  DepartureLog log{.registry = &registry,
                   .replacement = &replacement,
                   .ids = {},
                   .nested_rejected = false};
  departed.departure_context = &log;
  departed.on_departure = record_departure;

  registry.register_target(departed, box(0.0f, 0.0f));
  registry.register_target(retained, box(10.0f, 10.0f));
  registry.register_target(departed, box(20.0f, 20.0f));
  assert(registry.dispatch_frame({.position = {10.0f, 10.0f}}) ==
         InputGeneration{2});
  assert(registry.generation() == InputGeneration{2});
  const auto first = registry.previous_registrations();
  assert(first.size() == 3);
  assert(first[0] == &departed && first[1] == &retained &&
         first[2] == &departed);
  assert(log.ids.empty());

  registry.register_target(retained, box(10.0f, 10.0f));
  registry.register_target(retained, box(15.0f, 15.0f));
  assert(registry.dispatch_frame({.position = {15.0f, 15.0f}}) ==
         InputGeneration{3});
  assert(log.ids.size() == 1 && log.ids.front() == InputTargetId{20});
  assert(log.nested_rejected);
  assert(registry.registration_count() == 0);
  const auto second = registry.previous_registrations();
  assert(second.size() == 3);
  assert(second[0] == &retained && second[1] == &retained &&
         second[2] == &replacement);

  registry.dispatch_frame({.position = {}});
  assert(log.ids.size() == 1);
  registry.reset();
  assert(registry.previous_registrations().empty());
}

void scroll_scissor_membership_and_lifetime() {
  InputRegistry registry;
  PointerTarget target{.id = {30}, .clip = ScreenClip{0, 0, 10, 10}};
  registry.register_target(target, box(0, 0, 20, 20));
  assert(target.region[0].x == 0 && target.region[0].y == 0);
  assert(target.region[2].x == 10 && target.region[2].y == 10);
  for (const auto point : {Point{0, 0}, Point{10, 0}, Point{5, 5}, Point{10, 10}})
    assert(registry.dispatch_pointer({.position = point}, {1}) == target.id);
  assert(!registry.dispatch_pointer({.position = {-0.001f, 5}}, {2}));
  assert(!registry.dispatch_pointer({.position = {5, 10.001f}}, {2}));

  for (const auto clip : {ScreenClip{10, 0, 20, 10},
                          ScreenClip{10, 10, 20, 20},
                          ScreenClip{0, 0, 0, 10},
                          ScreenClip{10, 0, 0, 10},
                          ScreenClip{0, 0,
                                     std::numeric_limits<float>::quiet_NaN(),
                                     10}}) {
    registry.clear_registrations();
    target.clip = clip;
    registry.register_target(target, box(0, 0, 20, 20));
    assert(registry.registration_count() == 1);
    assert(!registry.dispatch_pointer({.position = {10, 5}}, {3}));
  }

  target.clip = ScreenClip{-5, -5, 5, 5};
  registry.register_target(target, box(0, 0, 20, 20));
  target.retain_capture = true;
  registry.dispatch_pointer(
      {.position = {0, 0}, .primary_down = true, .primary_pressed = true}, {4});
  target.clip = ScreenClip{20, 20, 30, 30};
  registry.clear_registrations();
  registry.register_target(target, box(0, 0, 20, 20));
  assert(registry.dispatch_pointer(
             {.position = {50, 50}, .primary_released = true}, {5}) == target.id);
  assert(target.pointer.primary_released);
  assert(!registry.dispatch_pointer({.position = {0, 0}}, {6}));

  target.clip.reset();
  registry.register_target(target, box(0, 0, 20, 20));
  assert(registry.dispatch_pointer({.position = {-5, -5}}, {7}) == target.id);
  registry.clear_registrations();
  assert(!registry.dispatch_pointer({.position = {-5, -5}}, {8}));
}

}  // namespace

int main() {
  append_order_and_geometry();
  pointer_edges();
  independent_touch_ownership();
  touch_order_fast_taps_and_current_geometry();
  independent_click_and_gesture_ownership();
  gesture_owner_forget_clears_points_but_keeps_contact();
  gesture_target_click_mouse_and_frame_history();
  touch_departure_forget_and_reset();
  per_target_cursor();
  independent_wheel_recipient();
  wheel_recipient_does_not_follow_mouse_capture();
  non_text_focus_keyboard_and_lifetime();
  uncaptured_drag_cancels();
  explicit_capture_generation();
  registration_lifecycle();
  frame_membership_and_departure();
  scroll_scissor_membership_and_lifetime();
}

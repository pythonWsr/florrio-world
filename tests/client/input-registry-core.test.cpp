#include "input/registry.hpp"

#include <cassert>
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
  uncaptured_drag_cancels();
  explicit_capture_generation();
  registration_lifecycle();
  frame_membership_and_departure();
  scroll_scissor_membership_and_lifetime();
}

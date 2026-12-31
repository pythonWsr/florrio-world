#include "input/registry.hpp"

#include <bit>
#include <cstdint>
#include <deque>
#include <iostream>
#include <vector>

using namespace florr::client::input;

void write_point(const TouchPoint& point) {
  std::cout << "[\"" << point.identifier.value << "\","
            << std::bit_cast<std::uint32_t>(point.position.x) << ','
            << std::bit_cast<std::uint32_t>(point.position.y) << ','
            << std::bit_cast<std::uint32_t>(point.previous.x) << ','
            << std::bit_cast<std::uint32_t>(point.previous.y) << ','
            << point.newly_started << ']';
}

int main() {
  InputRegistry registry;
  std::deque<PointerTarget> targets;
  char operation;
  while (std::cin >> operation) {
    if (operation == 'R') {
      registry.reset();
      targets.clear();
    } else if (operation == 'C') {
      unsigned kind;
      std::cin >> kind;
      targets.emplace_back();
      targets.back().id = {static_cast<std::uint32_t>(targets.size())};
      targets.back().gesture_target = kind == 1;
      targets.back().accepts_wheel = kind == 1;
      targets.back().accepts_focus = kind == 2;
    } else if (operation == 'F') {
      unsigned width, height, registrations, removed, event_count;
      std::cin >> width >> height >> registrations >> removed >> event_count;
      PointerFrame mouse{};
      std::cin >> mouse.position.x >> mouse.position.y >> mouse.primary_down
               >> mouse.primary_pressed >> mouse.primary_released
               >> mouse.secondary_pressed;
      FocusFrame focus{};
      std::cin >> focus.desktop_pointer >> focus.dismiss_pressed
               >> focus.activation_pressed >> focus.activation_held;
      for (unsigned index = 0; index < registrations; ++index) {
        unsigned target;
        float x, y, w, h;
        std::cin >> target >> x >> y >> w >> h;
        registry.register_target(targets.at(target),
            rectangle({1, 0, 0, 1, 0, 0}, x, y, w, h));
      }
      for (unsigned index = 0; index < removed; ++index) {
        unsigned target;
        std::cin >> target;
        registry.forget_target(targets.at(target));
      }
      std::vector<TouchEvent> events(event_count);
      for (auto& event : events) {
        unsigned phase;
        std::cin >> phase >> event.identifier.value
                 >> event.position.x >> event.position.y;
        event.phase = static_cast<TouchPhase>(phase);
        event.position.x *= static_cast<float>(width);
        event.position.y *= static_cast<float>(height);
      }
      if (!registry.dispatch_frame(mouse, events, focus))
        return 1;
      std::cout << "{\"summary\":[" << registry.active_touch_count();
      for (const auto& target : targets)
        std::cout << ',' << (target.pointer.generation == registry.generation())
                  << ',' << target.pointer.active_touches
                  << ',' << target.pointer.released_touches
                  << ',' << target.pointer.gesture_touches.size()
                  << ',' << target.pointer.primary_down
                  << ',' << target.pointer.primary_pressed
                  << ',' << target.pointer.primary_released
                  << ',' << target.pointer.secondary_pressed
                  << ',' << target.pointer.hovered
                  << ',' << target.pointer.keyboard_down
                  << ',' << target.pointer.keyboard_pressed;
      std::cout << "],\"gestures\":[";
      bool first_target = true;
      for (const auto& target : targets) {
        if (!first_target) std::cout << ',';
        first_target = false;
        std::cout << '[';
        bool first_point = true;
        for (const auto identifier : target.pointer.gesture_touches) {
          if (!first_point) std::cout << ',';
          first_point = false;
          const auto* point = registry.touch_point(identifier);
          if (!point) return 4;
          write_point(*point);
        }
        std::cout << ']';
      }
      std::cout << "],\"contacts\":[";
      bool first_contact = true;
      for (const auto& contact : registry.touch_contacts()) {
        if (!first_contact) std::cout << ',';
        first_contact = false;
        std::cout << '[';
        write_point(contact.point);
        std::cout << ',' << (contact.click_target ? contact.click_target->id.value : 0)
                  << ',' << (contact.gesture_target ? contact.gesture_target->id.value : 0)
                  << ']';
      }
      const auto* wheel = registry.wheel_target();
      const auto* focused = registry.focused_target();
      std::cout << "],\"wheelTarget\":" << (wheel ? wheel->id.value : 0)
                << ",\"focusedTarget\":" << (focused ? focused->id.value : 0)
                << "}\n";
    } else {
      return 2;
    }
  }
  return std::cin.eof() ? 0 : 3;
}

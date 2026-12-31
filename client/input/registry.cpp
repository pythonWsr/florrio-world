#include "input/registry.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace florr::client::input {
namespace {

Rectangle scissored(const Rectangle& region, ScreenClip clip) noexcept {
  for (const auto point : region)
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) return {};
  if (!std::isfinite(clip.left) || !std::isfinite(clip.top) ||
      !std::isfinite(clip.right) || !std::isfinite(clip.bottom))
    return {};
  if (region[0].y != region[1].y || region[1].x != region[2].x ||
      region[2].y != region[3].y || region[3].x != region[0].x)
    return {};

  const float left = std::max(std::min(region[0].x, region[2].x), clip.left);
  const float right = std::min(std::max(region[0].x, region[2].x), clip.right);
  const float top = std::max(std::min(region[0].y, region[2].y), clip.top);
  const float bottom = std::min(std::max(region[0].y, region[2].y), clip.bottom);
  if (!(left < right && top < bottom)) return {};
  auto result = region;
  for (auto& point : result) {
    point.x = std::clamp(point.x, left, right);
    point.y = std::clamp(point.y, top, bottom);
  }
  return result;
}

void prepare_target(PointerTarget& target, InputGeneration generation) noexcept {
  target.pointer.generation = generation;
  target.pointer.primary_pressed = false;
  target.pointer.primary_released = false;
  target.pointer.secondary_pressed = false;
  target.pointer.keyboard_pressed = false;
  target.pointer.released_touches = 0;
}

void select_target(PointerTarget& target, const PointerFrame& frame) noexcept {
  target.pointer.hovered = true;
  if (frame.primary_pressed) {
    target.pointer.primary_down = true;
    target.pointer.primary_pressed = true;
  }
  if (frame.secondary_pressed) target.pointer.secondary_pressed = true;
  if (frame.primary_released && target.pointer.primary_down) {
    target.pointer.primary_released = true;
    target.pointer.primary_down = false;
  }
}

void clear_touch_state(PointerTarget& target) noexcept {
  target.pointer.active_touches = 0;
  target.pointer.released_touches = 0;
  target.pointer.gesture_touches.clear();
}

}  // namespace

void InputRegistry::reset() noexcept {
  for (auto* target : previous_) clear_touch_state(*target);
  for (auto* target : registrations_) clear_touch_state(*target);
  for (const auto& contact : contacts_) {
    if (contact.click_target) clear_touch_state(*contact.click_target);
    if (contact.gesture_target) clear_touch_state(*contact.gesture_target);
  }
  contacts_.clear();
  registrations_.clear();
  previous_.clear();
  membership_.clear();
  departures_.clear();
  selected_ = nullptr;
  wheel_target_ = nullptr;
  focus_target(nullptr);
}

void InputRegistry::register_target(PointerTarget& target,
                                    const Rectangle& region) {
  target.region = target.clip ? scissored(region, *target.clip) : region;
  registrations_.push_back(&target);
}

void InputRegistry::clear_registrations() noexcept {
  registrations_.clear();
}

void InputRegistry::forget_target(PointerTarget& target) noexcept {
  detach_touches(target);
  std::erase(registrations_, &target);
  std::erase(previous_, &target);
  std::erase(membership_, &target);
  std::replace(departures_.begin(), departures_.end(), &target,
               static_cast<PointerTarget*>(nullptr));
  if (selected_ == &target) selected_ = nullptr;
  if (wheel_target_ == &target) wheel_target_ = nullptr;
  if (focused_ == &target) focused_ = nullptr;
}

std::size_t InputRegistry::registration_count() const noexcept {
  return registrations_.size();
}

std::span<PointerTarget* const>
InputRegistry::previous_registrations() const noexcept {
  return previous_;
}

std::optional<InputTargetId> InputRegistry::selected_target() const noexcept {
  return selected_ ? std::optional(selected_->id) : std::nullopt;
}

const PointerTarget* InputRegistry::wheel_target() const noexcept {
  return wheel_target_;
}

const PointerTarget* InputRegistry::focused_target() const noexcept {
  return focused_;
}

void InputRegistry::focus_target(PointerTarget* target) noexcept {
  if (focused_ == target) return;
  if (focused_) focused_->pointer.keyboard_down = false;
  focused_ = target;
}

void InputRegistry::advance_focus() noexcept {
  if (previous_.empty()) return;
  auto first = previous_.begin();
  if (focused_) {
    const auto current = std::find(first, previous_.end(), focused_);
    if (current == previous_.end()) return;
    first = current + 1;
  }
  const auto visit = [&](auto begin, auto end) noexcept {
    for (auto entry = begin; entry != end; ++entry) {
      if (*entry == focused_) return true;
      if ((*entry)->accepts_focus) {
        focus_target(*entry);
        return true;
      }
    }
    return false;
  };
  if (!visit(first, previous_.end())) visit(previous_.begin(), first);
}

InputGeneration InputRegistry::generation() const noexcept {
  return generation_;
}

CursorStyle InputRegistry::cursor() const noexcept {
  return selected_ ? selected_->cursor : CursorStyle::default_cursor;
}

std::size_t InputRegistry::active_touch_count() const noexcept {
  return contacts_.size();
}

std::span<const TouchContact> InputRegistry::touch_contacts() const noexcept {
  return contacts_;
}

const TouchPoint* InputRegistry::touch_point(
    TouchIdentifier identifier) const noexcept {
  const auto contact = std::find_if(
      contacts_.begin(), contacts_.end(), [&](const TouchContact& current) {
        return current.point.identifier == identifier;
      });
  return contact == contacts_.end() ? nullptr : &contact->point;
}

void InputRegistry::detach_touches(PointerTarget& target) noexcept {
  for (auto& contact : contacts_) {
    if (contact.click_target == &target) contact.click_target = nullptr;
    if (contact.gesture_target == &target) contact.gesture_target = nullptr;
  }
  clear_touch_state(target);
}

std::optional<InputTargetId> InputRegistry::dispatch_pointer(
    const PointerFrame& frame, InputGeneration generation,
    FocusFrame focus) noexcept {
  if (dispatching_frame_) return std::nullopt;
  const auto result = route_pointer(frame, generation);
  route_focus(frame, generation, focus);
  return result;
}

void InputRegistry::prepare_departures() {
  const std::less<PointerTarget*> less;
  membership_.assign(registrations_.begin(), registrations_.end());
  std::sort(membership_.begin(), membership_.end(), less);
  membership_.erase(std::unique(membership_.begin(), membership_.end()),
                    membership_.end());

  departures_.clear();
  for (auto* target : previous_) {
    if (target == nullptr ||
        std::binary_search(membership_.begin(), membership_.end(), target,
                           less) ||
        std::find(departures_.begin(), departures_.end(), target) !=
            departures_.end()) {
      continue;
    }
    departures_.push_back(target);
  }
}

std::optional<InputGeneration> InputRegistry::dispatch_frame(
    const PointerFrame& frame, std::span<const TouchEvent> touches,
    FocusFrame focus) noexcept {
  if (dispatching_frame_) return std::nullopt;
  dispatching_frame_ = true;
  generation_.value += 1;
  route_pointer(frame, generation_);
  reset_touch_frame_flags();
  route_touches(touches);
  route_focus(frame, generation_, focus);
  prepare_departures();

  // Hooks may forget and destroy another queued target, or reset the registry.
  // Keep indices stable for forget; reset can safely shorten the entire queue.
  for (std::size_t index = 0; index < departures_.size(); ++index) {
    auto* target = departures_[index];
    if (target && target->on_departure)
      target->on_departure(target->departure_context, *target);
  }
  departures_.clear();
  previous_.swap(registrations_);
  registrations_.clear();
  dispatching_frame_ = false;
  return generation_;
}

void InputRegistry::reset_touch_frame_flags() noexcept {
  for (auto& contact : contacts_) {
    contact.point.newly_started = false;
    contact.point.previous = contact.point.position;
  }
}

void InputRegistry::route_touches(std::span<const TouchEvent> events) {
  for (const auto& event : events) {
    if (event.phase == TouchPhase::begin) {
      PointerTarget* click_target = nullptr;
      PointerTarget* gesture_target = nullptr;
      for (auto entry = registrations_.rbegin(); entry != registrations_.rend();
           ++entry) {
        auto& target = **entry;
        if (!contains(target.region, event.position)) continue;
        if (!click_target) click_target = &target;
        if (target.gesture_target) {
          gesture_target = &target;
          break;
        }
      }
      focus_target(click_target && click_target->accepts_focus
                       ? click_target : nullptr);
      if (!click_target && !gesture_target) continue;
      contacts_.push_back({{event.identifier, event.position, event.position,
                            true}, click_target, gesture_target});
      if (click_target) ++click_target->pointer.active_touches;
      if (gesture_target)
        gesture_target->pointer.gesture_touches.push_back(
            event.identifier);
      continue;
    }

    const auto contact = std::find_if(
        contacts_.begin(), contacts_.end(), [&](const TouchContact& current) {
          return current.point.identifier == event.identifier;
        });
    if (contact == contacts_.end()) continue;
    contact->point.position = event.position;
    if (event.phase != TouchPhase::end) continue;
    if (auto* target = contact->click_target) {
      if (contains(target->region, event.position))
        ++target->pointer.released_touches;
      --target->pointer.active_touches;
    }
    if (auto* target = contact->gesture_target) {
      const auto owned = std::find(target->pointer.gesture_touches.begin(),
                                   target->pointer.gesture_touches.end(),
                                   contact->point.identifier);
      if (owned != target->pointer.gesture_touches.end())
        target->pointer.gesture_touches.erase(owned);
    }
    contacts_.erase(contact);
  }
}

void InputRegistry::route_focus(const PointerFrame& frame,
                                InputGeneration generation,
                                FocusFrame focus) noexcept {
  if (focus.dismiss_pressed) focus_target(nullptr);
  if (focus.desktop_pointer && frame.primary_pressed)
    focus_target(selected_ && selected_->accepts_focus ? selected_ : nullptr);
  if (!focused_) return;
  if (focused_->pointer.generation != generation) {
    focus_target(nullptr);
    return;
  }
  if (focus.activation_pressed) {
    focused_->pointer.keyboard_down = true;
    focused_->pointer.keyboard_pressed = true;
  }
  if (!focus.activation_held) focused_->pointer.keyboard_down = false;
}

std::optional<InputTargetId> InputRegistry::route_pointer(
    const PointerFrame& frame, InputGeneration generation) noexcept {
  PointerTarget* selected = nullptr;
  wheel_target_ = nullptr;
  if (selected_ && selected_->retain_capture &&
      ((selected_->pointer.generation == generation &&
        selected_->pointer.primary_down) ||
       frame.primary_released)) {
    selected = selected_;
    prepare_target(*selected, generation);
    select_target(*selected, frame);
  }

  for (auto entry = registrations_.rbegin(); entry != registrations_.rend();
       ++entry) {
    auto& target = **entry;
    if (!wheel_target_ && target.accepts_wheel &&
        contains(target.region, frame.position))
      wheel_target_ = &target;
    if (&target == selected) continue;
    prepare_target(target, generation);
    if (!selected && contains(target.region, frame.position)) {
      selected = &target;
      select_target(target, frame);
    } else {
      target.pointer.primary_down = false;
      target.pointer.hovered = false;
    }
    if (!frame.primary_down) {
      target.pointer.primary_down = false;
      target.pointer.primary_pressed = false;
    }
  }

  selected_ = selected;
  return selected_target();
}

}  // namespace florr::client::input

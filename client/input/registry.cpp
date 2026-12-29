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

}  // namespace

void InputRegistry::reset() noexcept {
  registrations_.clear();
  previous_.clear();
  membership_.clear();
  departures_.clear();
  selected_ = nullptr;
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
  std::erase(registrations_, &target);
  std::erase(previous_, &target);
  std::replace(departures_.begin(), departures_.end(), &target,
               static_cast<PointerTarget*>(nullptr));
  if (selected_ == &target) selected_ = nullptr;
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

InputGeneration InputRegistry::generation() const noexcept {
  return generation_;
}

std::optional<InputTargetId> InputRegistry::dispatch_pointer(
    const PointerFrame& frame, InputGeneration generation) noexcept {
  if (dispatching_frame_) return std::nullopt;
  return route_pointer(frame, generation);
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
    const PointerFrame& frame) noexcept {
  if (dispatching_frame_) return std::nullopt;
  dispatching_frame_ = true;
  generation_.value += 1;
  route_pointer(frame, generation_);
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

std::optional<InputTargetId> InputRegistry::route_pointer(
    const PointerFrame& frame, InputGeneration generation) noexcept {
  PointerTarget* selected = nullptr;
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

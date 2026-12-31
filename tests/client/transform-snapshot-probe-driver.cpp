#include "world/transform_owner.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>

namespace {

using namespace florr::client;

struct Clock {
  double time{};
  double step{};
  unsigned reads{};
  static double read(void* context) noexcept {
    auto& clock = *static_cast<Clock*>(context);
    const double value = clock.time;
    clock.time += clock.step;
    ++clock.reads;
    return value;
  }
};

double number() {
  std::uint64_t bits{};
  std::cin >> std::hex >> bits;
  return std::bit_cast<double>(bits);
}

core::ScalarAnimation scalar() {
  core::ScalarAnimation value{
      .previous = number(), .target = number(), .timestamp = number()};
  unsigned active{};
  std::cin >> std::dec >> active;
  value.active = active != 0;
  return value;
}

void write(double value) {
  std::cout << std::hex << std::setfill('0') << std::setw(16)
            << std::bit_cast<std::uint64_t>(value) << ' ';
}

void write(const world::TransformPose& pose) {
  write(pose.position.x);
  write(pose.position.y);
  write(pose.angle);
}

void project(world::TransformOwner& owner, const Clock& clock) {
  for (unsigned index = 0; index < 2; ++index) {
    const world::EntityHandle handle{32769 + index};
    const auto* state = owner.state(handle);
    const auto* snapshot = owner.snapshot(handle);
    for (const auto* value : {&state->animation.x, &state->animation.y,
                              &state->animation.angle}) {
      write(value->previous);
      write(value->target);
      write(value->timestamp);
      std::cout << std::dec << value->active << ' ';
    }
    write(snapshot->before);
    write(snapshot->after);
    std::cout << std::dec << snapshot->cached_parent.has_value() << ' ';
    write(snapshot->cached_parent_pose);
    for (const auto* pending : {&state->animation.pending_x,
                                &state->animation.pending_y,
                                &state->animation.pending_angle})
      std::cout << pending->has_value() << ' ';
  }
  std::cout << std::dec << clock.reads << '\n';
}

}  // namespace

int main() {
  unsigned mode{};
  while (std::cin >> std::dec >> mode) {
    world::TransformOwner owner;
    const world::EntityHandle parent{32769}, child{32770};
    owner.install(parent);
    owner.install(child);
    owner.set_parent(child, parent);
    for (unsigned index = 0; index < 2; ++index) {
      auto* animation = owner.animation(world::EntityHandle{32769 + index});
      animation->x = scalar();
      animation->y = scalar();
      animation->angle = scalar();
    }
    const double first_time = number(), first_step = number();
    const double second_time = number(), second_step = number();
    const double parent_x = number(), parent_y = number(), parent_angle = number();
    const double child_x = number(), child_y = number(), child_angle = number();
    Clock clock{.time = first_time, .step = first_step};
    const core::ScalarClock source{&clock, &Clock::read};
    owner.begin_snapshot();
    (void)owner.resolve_snapshot(child, source);
    project(owner, clock);
    (void)owner.resolve_snapshot(child, source);
    project(owner, clock);
    owner.set_parent(child, std::nullopt);
    if (mode & 1) {
      auto* animation = owner.animation(parent);
      animation->pending_x = parent_x;
      animation->pending_y = parent_y;
      animation->pending_angle = parent_angle;
    }
    if (mode & 2) {
      auto* animation = owner.animation(child);
      animation->pending_x = child_x;
      animation->pending_y = child_y;
      animation->pending_angle = child_angle;
    }
    clock = {.time = second_time, .step = second_step};
    owner.begin_snapshot();
    (void)owner.resolve_snapshot(child, source);
    project(owner, clock);
    (void)owner.resolve_snapshot(child, source);
    project(owner, clock);
  }
}

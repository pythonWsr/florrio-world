#include "world/transform_owner.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {

using namespace florr::client;

struct Clock {
  double time{};
  double step{};
  unsigned reads{};

  static double read(void* context) noexcept {
    auto& clock = *static_cast<Clock*>(context);
    const auto value = clock.time;
    clock.time += clock.step;
    ++clock.reads;
    return value;
  }
};

double read_double() {
  std::uint64_t bits;
  std::cin >> std::hex >> bits;
  return std::bit_cast<double>(bits);
}

float read_float() {
  std::uint32_t bits;
  std::cin >> std::hex >> bits;
  return std::bit_cast<float>(bits);
}

core::ScalarAnimation read_animation() {
  core::ScalarAnimation result;
  result.previous = read_double();
  result.target = read_double();
  result.timestamp = read_double();
  unsigned active;
  std::cin >> std::dec >> active;
  result.active = active != 0;
  return result;
}

void write(double value) {
  std::cout << std::hex << std::setfill('0') << std::setw(16)
            << std::bit_cast<std::uint64_t>(value) << ' ';
}

world::EntityHandle handle(unsigned index) {
  return world::EntityHandle{32769u + index};
}

void project(world::TransformOwner& owner, unsigned count,
             const Clock& clock) {
  for (unsigned index = 0; index < count; ++index) {
    const auto* state = owner.state(handle(index));
    std::cout << state->resolved << ' ';
    write(state->world.position.x);
    write(state->world.position.y);
    write(state->world.angle);
  }
  std::cout << std::dec << clock.reads << '\n';
}

}  // namespace

int main() {
  unsigned count;
  while (std::cin >> std::dec >> count) {
    int selected;
    std::cin >> selected;
    Clock clock{.time = read_double(), .step = read_double()};
    const double next_time = read_double();
    const double next_step = read_double();
    const world::TransformOwnerView view{
        .selected = selected < 0
                        ? std::nullopt
                        : std::optional{handle(static_cast<unsigned>(selected))},
        .selected_offset = {read_float(), read_float()},
    };
    world::TransformOwner owner;
    for (unsigned index = 0; index < count; ++index) owner.install(handle(index));
    for (unsigned index = 0; index < count; ++index) {
      int parent;
      unsigned independent;
      std::cin >> std::dec >> parent >> independent;
      if (parent >= 0)
        owner.set_parent(handle(index), handle(static_cast<unsigned>(parent)));
      owner.set_independent_angle(handle(index), independent != 0);
      auto* animation = owner.animation(handle(index));
      animation->x = read_animation();
      animation->y = read_animation();
      animation->angle = read_animation();
    }
    const auto source = core::ScalarClock{&clock, &Clock::read};
    (void)owner.resolve_world(handle(count - 1), view, source);
    project(owner, count, clock);
    (void)owner.resolve_world(handle(count - 1), view, source);
    project(owner, count, clock);
    owner.begin_frame();
    clock = {.time = next_time, .step = next_step};
    (void)owner.resolve_world(handle(count - 1), view, source);
    project(owner, count, clock);
  }
}

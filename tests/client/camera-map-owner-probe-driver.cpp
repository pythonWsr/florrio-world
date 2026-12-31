#include "world/camera_map_owner.hpp"

#include <bit>
#include <cassert>
#include <cstdint>
#include <iomanip>
#include <iostream>

namespace {

using namespace florr::client;

float read_float() {
  std::uint32_t value;
  std::cin >> std::hex >> value;
  return std::bit_cast<float>(value);
}

double read_double() {
  std::uint64_t value;
  std::cin >> std::hex >> value;
  return std::bit_cast<double>(value);
}

void write(float value) {
  std::cout << std::hex << std::setfill('0') << std::setw(8) << std::bit_cast<std::uint32_t>(value)
            << ' ';
}

void write(double value) {
  std::cout << std::hex << std::setfill('0') << std::setw(16) << std::bit_cast<std::uint64_t>(value)
            << ' ';
}

core::FloatScalarAnimation read_axis() {
  core::FloatScalarAnimation axis;
  axis.previous = read_float();
  axis.target = read_float();
  axis.timestamp = read_double();
  unsigned active;
  std::cin >> std::dec >> active;
  axis.active = active != 0;
  return axis;
}

void write(const core::FloatScalarAnimation& axis) {
  write(axis.previous);
  write(axis.target);
  write(axis.timestamp);
  std::cout << std::dec << axis.active << ' ';
}

}  // namespace

int main() {
  char operation;
  while (std::cin >> operation) {
    if (operation == 'M') {
      unsigned initialized, profile, limit;
      std::uint32_t cached, incoming;
      std::cin >> std::dec >> initialized >> cached >> incoming;
      world::CameraMapState state{
          .identity = {initialized ? cached : 0},
          .zoom_multiplier = read_float(),
          .zoom_accumulator = read_float(),
      };
      const auto view_zoom = read_float();
      std::cin >> std::dec >> profile;
      const auto decay = read_double();
      std::cin >> std::dec >> limit;
      const auto latch_a = read_float();
      const auto latch_b = read_float();
      world::CameraWireAnimationState animation{read_axis(), read_axis()};
      const auto result = world::resolve_camera_map(state,
                                                    {.identity = {incoming},
                                                     .view_zoom = view_zoom,
                                                     .profile_zoom_mode = profile == 2,
                                                     .zoom_decay_seconds = decay,
                                                     .zoom_limit = limit != 0},
                                                    animation);
      assert(result.identity_changed == result.reset_renderer_transition);
      std::cout << std::dec << state.identity.entity_handle << ' ';
      write(state.zoom_multiplier);
      write(state.zoom_accumulator);
      write(result.reset_renderer_transition ? 1.0f : latch_a);
      write(result.reset_renderer_transition ? 1.0f : latch_b);
      write(animation.x);
      write(animation.y);
      write(result.zoom_target);
      std::cout << '\n';
      continue;
    }
    assert(operation == 'B');
    unsigned present, disabled;
    world::CameraMapBoundsInput input;
    world::MapExtents extents;
    std::cin >> std::dec >> present >> disabled >> input.viewport.width >> input.viewport.height >>
        extents.extent_x_a >> extents.extent_x_b >> extents.extent_y_a >> extents.extent_y_b;
    input.target = {read_float(), read_float(), read_float()};
    if (present) {
      input.resource = world::CameraMapResource{extents, disabled != 0};
    }
    const auto result = world::resolve_camera_map_bounds(input);
    write(result.x);
    write(result.y);
    write(result.zoom);
    std::cout << '\n';
  }
}

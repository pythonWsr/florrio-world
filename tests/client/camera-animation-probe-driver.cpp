#include "world/camera.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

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

float read_float() {
  std::uint32_t value;
  std::cin >> std::hex >> value;
  return std::bit_cast<float>(value);
}

float read_wire_float() {
  std::uint32_t value;
  std::cin >> std::hex >> value;
  std::array<std::byte, 4> bytes{};
  for (unsigned index = 0; index < bytes.size(); ++index)
    bytes[index] = static_cast<std::byte>(value >> (index * 8));
  net::PacketReader reader(bytes);
  return reader.read_finite_float32();
}

double read_double() {
  std::uint64_t value;
  std::cin >> std::hex >> value;
  return std::bit_cast<double>(value);
}

void write(float value) {
  std::cout << std::hex << std::setfill('0') << std::setw(8)
            << std::bit_cast<std::uint32_t>(value) << ' ';
}

void write(double value) {
  std::cout << std::hex << std::setfill('0') << std::setw(16)
            << std::bit_cast<std::uint64_t>(value) << ' ';
}

void write(const core::FloatScalarAnimation& state) {
  write(state.previous);
  write(state.target);
  write(state.timestamp);
  std::cout << state.active << ' ';
}

}  // namespace

int main() {
  Clock clock;
  world::CameraWireAnimation animation(
      {.context = &clock, .read = &Clock::read});
  net::WorldViewState state;
  char operation;
  while (std::cin >> operation) {
    if (operation == 'R') {
      animation.reset();
      state = {};
      continue;
    }
    if (operation == 'F') {
      world::CameraFollowState follow;
      unsigned following, followed;
      std::cin >> std::dec >> following >> followed;
      follow.following = following != 0;
      follow.x = read_float();
      follow.y = read_float();
      follow.blend = read_float();
      const world::CameraFollowInput input{
          followed != 0, read_float(), read_float()};
      const auto delta = read_double();
      world::advance_camera_follow(follow, input, delta);
      std::cout << follow.following << ' ';
      write(follow.x);
      write(follow.y);
      write(follow.blend);
      std::cout << '\n';
      continue;
    }
    assert(operation == 'U' || operation == 'S');
    clock.time = read_double();
    clock.step = read_double();
    clock.reads = 0;
    if (operation == 'U') {
      unsigned full, axes;
      std::cin >> std::dec >> full >> axes;
      const auto x = read_wire_float();
      const auto y = read_wire_float();
      const auto mode = full ? net::WorldViewUpdateMode::full
                             : net::WorldViewUpdateMode::sparse;
      if (axes & 1) {
        state.camera_x = x;
        animation.observer().notify(net::WorldViewField::camera_x, state, mode);
      }
      if (axes & 2) {
        state.camera_y = y;
        animation.observer().notify(net::WorldViewField::camera_y, state, mode);
      }
      write(animation.state().x);
      write(animation.state().y);
      std::cout << '\n';
    } else {
      write(animation.x());
      write(animation.y());
      std::cout << std::dec << clock.reads << '\n';
    }
  }
}

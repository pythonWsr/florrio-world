#include "host/scalar_animation_abi.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

using florr::client::core::LinearMemory;
using florr::client::core::ScalarClock;
namespace host = florr::client::host;

struct Clock {
  double value{};
  double increment{};
  std::size_t calls{};

  ScalarClock source() noexcept {
    return {this, [](void* context) noexcept {
              auto& clock = *static_cast<Clock*>(context);
              const auto value = clock.value;
              clock.value += clock.increment;
              ++clock.calls;
              return value;
            }};
  }
};

void write_scalar(LinearMemory memory, std::uint32_t address, double previous,
                  double target, double timestamp,
                  std::uint8_t active) noexcept {
  memory.store<double>(address, 0, previous);
  memory.store<double>(address, 8, target);
  memory.store<double>(address, 16, timestamp);
  memory.store<std::uint8_t>(address, 24, active);
}

void read_only_boundaries() {
  std::array<std::byte, 512> bytes;
  bytes.fill(std::byte{0x5a});
  LinearMemory memory(bytes);
  write_scalar(memory, 96, 5.0, 17.0, 100.0, 0x7f);
  memory.store<float>(256, 0, 15.0f);
  memory.store<float>(256, 4, 7.0f);
  memory.store<double>(256, 8, 40.0);
  memory.store<std::uint8_t>(256, 16, 0x3f);
  const auto before = bytes;
  Clock clock{.value = 160.0};
  assert(host::interpolate_scalar(memory, 96, clock.source()) == 11.0);
  assert(host::interpolate_scalar_at(memory, 32, 64, clock.source()) == 11.0);
  assert(host::interpolate_angle(memory, 96, clock.source()) ==
         florr::client::core::interpolate_angle(
             {.previous = 5.0,
              .target = 17.0,
              .timestamp = 100.0,
              .active = true},
             clock.source()));
  clock.value = 70.0;
  assert(host::interpolate_float_scalar(memory, 256, clock.source()) == 9.0f);
  assert(bytes == before);
  assert(clock.calls == 5);
}

void pending_boundary() {
  constexpr std::uint32_t transform = 32;
  std::array<std::byte, 512> bytes;
  bytes.fill(std::byte{0x5a});
  LinearMemory memory(bytes);
  write_scalar(memory, transform + 64, 0.0, 10.0, 0.0, 7);
  write_scalar(memory, transform + 96, 4.0, 8.0, 0.0, 0);
  write_scalar(memory, transform + 128, 0.5, 1.0, 0.0, 1);
  memory.store<double>(transform, 160, 20.0);
  memory.store<std::uint8_t>(transform, 168, 0x7f);
  memory.store<double>(transform, 176, 16.0);
  memory.store<std::uint8_t>(transform, 184, 0x3f);
  memory.store<double>(transform, 192, 1.5);
  memory.store<std::uint8_t>(transform, 200, 1);

  auto expected_bytes = bytes;
  LinearMemory expected(expected_bytes);
  write_scalar(expected, transform + 64, 20.0, 20.0, 61.0, 7);
  write_scalar(expected, transform + 96, 16.0, 16.0, 62.0, 1);
  write_scalar(expected, transform + 128, 1.5, 1.5, 64.0, 1);
  expected.store<std::uint8_t>(transform, 168, 0);
  expected.store<std::uint8_t>(transform, 184, 0);
  expected.store<std::uint8_t>(transform, 200, 0);

  Clock clock{.value = 60.0, .increment = 1.0};
  host::snap_pending_transform(memory, transform, clock.source());
  assert(bytes == expected_bytes);
  assert(clock.calls == 5);
  host::snap_pending_transform(memory, transform, clock.source());
  assert(bytes == expected_bytes);
  assert(clock.calls == 5);
}

void transform_animation_roundtrip() {
  constexpr std::uint32_t transform = 32;
  constexpr std::uint64_t inactive_payload = 0x7ff8000012345678ull;
  std::array<std::byte, 512> bytes;
  bytes.fill(std::byte{0xa5});
  LinearMemory memory(bytes);
  write_scalar(memory, transform + 64, 1.0, 2.0, 3.0, 0x7f);
  write_scalar(memory, transform + 96, 4.0, 5.0, 6.0, 0);
  write_scalar(memory, transform + 128, 7.0, 8.0, 9.0, 0x80);
  memory.store<double>(transform, 160, 10.0);
  memory.store<std::uint8_t>(transform, 168, 0x9b);
  memory.store<std::uint64_t>(transform, 176, inactive_payload);
  memory.store<std::uint8_t>(transform, 184, 0);
  memory.store<double>(transform, 192, -4.5);
  memory.store<std::uint8_t>(transform, 200, 0x3f);

  const auto before = bytes;
  auto animation = host::read_transform_animation(memory, transform);
  assert(animation.x.previous == 1.0 && animation.x.target == 2.0 &&
         animation.x.timestamp == 3.0 && animation.x.active);
  assert(animation.y.previous == 4.0 && animation.y.target == 5.0 &&
         animation.y.timestamp == 6.0 && !animation.y.active);
  assert(animation.angle.previous == 7.0 && animation.angle.target == 8.0 &&
         animation.angle.timestamp == 9.0 && animation.angle.active);
  assert(animation.pending_x == 10.0);
  assert(!animation.pending_y);
  assert(animation.pending_angle == -4.5);
  assert(bytes == before);
  host::write_transform_animation(memory, transform, animation);
  assert(bytes == before);
  assert(memory.load<std::uint64_t>(transform, 176) == inactive_payload);

  animation.x = {.previous = -1.0, .target = 12.0, .timestamp = 13.0,
                 .active = true};
  animation.y = {.previous = 14.0, .target = 15.0, .timestamp = 16.0,
                 .active = true};
  animation.angle = {.previous = 17.0, .target = 18.0, .timestamp = 19.0,
                     .active = false};
  animation.pending_x = 20.0;
  animation.pending_y = -0.0;
  animation.pending_angle.reset();

  auto expected_bytes = before;
  LinearMemory expected(expected_bytes);
  write_scalar(expected, transform + 64, -1.0, 12.0, 13.0, 0x7f);
  write_scalar(expected, transform + 96, 14.0, 15.0, 16.0, 1);
  write_scalar(expected, transform + 128, 17.0, 18.0, 19.0, 0);
  expected.store<double>(transform, 160, 20.0);
  expected.store<std::uint8_t>(transform, 168, 0x9b);
  expected.store<double>(transform, 176, -0.0);
  expected.store<std::uint8_t>(transform, 184, 1);
  expected.store<std::uint8_t>(transform, 200, 0);
  host::write_transform_animation(memory, transform, animation);
  assert(bytes == expected_bytes);

  animation = host::read_transform_animation(memory, transform);
  assert(animation.x.previous == -1.0 && animation.x.target == 12.0 &&
         animation.x.timestamp == 13.0 && animation.x.active);
  assert(animation.y.previous == 14.0 && animation.y.target == 15.0 &&
         animation.y.timestamp == 16.0 && animation.y.active);
  assert(animation.angle.previous == 17.0 && animation.angle.target == 18.0 &&
         animation.angle.timestamp == 19.0 && !animation.angle.active);
  assert(animation.pending_x == 20.0);
  assert(animation.pending_y &&
         std::bit_cast<std::uint64_t>(*animation.pending_y) ==
             std::bit_cast<std::uint64_t>(-0.0));
  assert(!animation.pending_angle);

  animation.pending_x.reset();
  animation.pending_y.reset();
  expected.store<std::uint8_t>(transform, 168, 0);
  expected.store<std::uint8_t>(transform, 184, 0);
  host::write_transform_animation(memory, transform, animation);
  assert(bytes == expected_bytes);
  animation = host::read_transform_animation(memory, transform);
  assert(!animation.pending_x && !animation.pending_y &&
         !animation.pending_angle);
  host::write_transform_animation(memory, transform, animation);
  assert(bytes == expected_bytes);
}

}  // namespace

int main() {
  read_only_boundaries();
  pending_boundary();
  transform_animation_roundtrip();
}

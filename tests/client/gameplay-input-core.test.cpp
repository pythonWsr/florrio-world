#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include "input/gameplay_input.hpp"
#include "net/gameplay_input_command.hpp"

using florr::client::input::GameplayInputPublication;
using florr::client::input::GameplayInputSample;
using florr::client::input::gameplay_rotation_control;
using florr::client::net::PacketWriter;
using florr::client::net::write_gameplay_input_command;

int main() {
  assert(gameplay_rotation_control(-1.0f) == 0);
  assert(gameplay_rotation_control(-0.0f) == 0);
  assert(gameplay_rotation_control(0.5f) == 127);
  assert(gameplay_rotation_control(1.0f) == 255);
  assert(gameplay_rotation_control(2.0f) == 255);
  assert(gameplay_rotation_control(std::numeric_limits<float>::infinity()) == 255);
  assert(gameplay_rotation_control(-std::numeric_limits<float>::infinity()) == 0);
  assert(gameplay_rotation_control(std::numeric_limits<float>::quiet_NaN()) == 0);

  GameplayInputPublication publication;
  GameplayInputSample sample{};
  assert(!publication.due(sample, 1000.0));
  sample.angle = 1.0f;
  assert(publication.due(sample, 0.0));
  publication.record(sample, 10.0);
  assert(publication.sent_once && !publication.pending);
  assert(!publication.due(sample, 1000.0));
  sample.distance = 1000.0f;
  assert(!publication.due(sample, 40.0));
  assert(publication.due(sample, std::nextafter(40.0, 100.0)));
  assert(!publication.due(sample, 9.0));
  publication.pending = true;
  assert(publication.due(sample, 10.0));
  publication.record(sample, 20.0);
  assert(!publication.pending && publication.last_publication_ms == 20.0);
  assert(publication.due(sample, 20.0, true));

  sample.angle = -0.0f;
  publication.record(sample, 0.0);
  sample.angle = 0.0f;
  assert(!publication.due(sample, 1000.0));
  sample.angle = std::numeric_limits<float>::quiet_NaN();
  publication.record(sample, 0.0);
  assert(publication.due(sample, 31.0));
  assert(!publication.due(sample, std::numeric_limits<double>::quiet_NaN()));

  sample = {0x1fffffffu, 1.0f, -0.0f, 127, 2.0f};
  const std::array<std::byte, 19> expected{
      std::byte{73}, std::byte{255}, std::byte{255}, std::byte{255},
      std::byte{255}, std::byte{1}, std::byte{0}, std::byte{0},
      std::byte{128}, std::byte{63}, std::byte{0}, std::byte{0},
      std::byte{0}, std::byte{128}, std::byte{127}, std::byte{0},
      std::byte{0}, std::byte{0}, std::byte{64}};
  std::array<std::byte, 24> storage{};
  storage.fill(std::byte{0x5a});
  PacketWriter writer(std::span(storage).subspan(2, 19));
  assert(write_gameplay_input_command(writer, sample));
  assert(writer.size() == expected.size());
  for (std::size_t index = 0; index < expected.size(); ++index)
    assert(writer.bytes()[index] == expected[index]);
  assert(storage[0] == std::byte{0x5a} && storage[1] == std::byte{0x5a});
  assert(storage[21] == std::byte{0x5a} && storage[23] == std::byte{0x5a});

  for (std::size_t capacity = 0; capacity < expected.size(); ++capacity) {
    storage.fill(std::byte{0x5a});
    PacketWriter short_writer(std::span(storage).subspan(2, capacity));
    assert(!write_gameplay_input_command(short_writer, sample));
    assert(short_writer.failed() && short_writer.size() == 0);
    for (const auto byte : storage) assert(byte == std::byte{0x5a});
  }
  sample = {};
  PacketWriter ordinary(storage);
  assert(write_gameplay_input_command(ordinary, sample));
  assert(ordinary.size() == 15);
}

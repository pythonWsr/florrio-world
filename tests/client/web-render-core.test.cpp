#include "render/canvas_commands.hpp"
#include "render/web_render.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

using florr::client::render::CanvasCommands;
using florr::client::render::WebRenderCommands;
using florr::client::render::render_web_frame;
using florr::client::render::reset_web_renderer;
using florr::client::world::WebAnimationState;

extern "C" {
const WebRenderCommands* web_render_frame(
    WebAnimationState*, float, float, double, std::uint32_t, std::uint32_t,
    std::uint32_t, float, float);
void web_render_reset();
}

namespace {

struct Command {
  std::uint8_t opcode{};
  std::uint32_t handle{};
  std::uint32_t resource{};
  std::array<std::uint32_t, 2> dimensions{};
  std::array<float, 8> values{};
  std::array<std::uint8_t, 3> color{};
  std::uint8_t option{};
};

class Reader {
 public:
  explicit Reader(std::span<const std::uint8_t> bytes) : bytes_(bytes) {}

  bool empty() const { return cursor_ == bytes_.size(); }

  template <class T>
  T read() {
    assert(cursor_ <= bytes_.size() && sizeof(T) <= bytes_.size() - cursor_);
    T value;
    std::memcpy(&value, bytes_.data() + cursor_, sizeof(T));
    cursor_ += sizeof(T);
    return value;
  }

 private:
  std::span<const std::uint8_t> bytes_;
  std::size_t cursor_{};
};

std::vector<Command> decode(const WebRenderCommands& stream) {
  assert(stream.bytes && stream.data);
  Reader reader({stream.data, stream.bytes});
  std::vector<Command> commands;
  while (!reader.empty()) {
    Command command;
    command.opcode = reader.read<std::uint8_t>();
    command.handle = reader.read<std::uint32_t>();
    std::size_t scalars = 0;
    switch (command.opcode) {
      case 0:
        for (auto& size : command.dimensions) size = reader.read<std::uint32_t>();
        command.option = reader.read<std::uint8_t>();
        break;
      case 2:
      case 52:
        command.option = reader.read<std::uint8_t>();
        break;
      case 3:
      case 4:
      case 14:
      case 17:
      case 61:
      case 70:
        break;
      case 6:
        scalars = 6;
        break;
      case 10:
        command.resource = reader.read<std::uint32_t>();
        command.option = reader.read<std::uint8_t>();
        break;
      case 21:
        for (auto& channel : command.color) channel = reader.read<std::uint8_t>();
        break;
      case 25:
      case 33:
      case 42:
      case 46:
        scalars = 1;
        break;
      case 36:
        command.resource = reader.read<std::uint32_t>();
        scalars = 8;
        break;
      case 63:
      case 64:
        scalars = 2;
        break;
      case 68:
        scalars = 4;
        break;
      default:
        assert(false);
        __builtin_trap();
    }
    for (std::size_t index = 0; index < scalars; ++index) {
      command.values[index] = reader.read<float>();
    }
    commands.push_back(command);
  }
  return commands;
}

std::size_t count(const std::vector<Command>& commands, std::uint8_t opcode) {
  return std::count_if(commands.begin(), commands.end(),
      [opcode](const Command& command) { return command.opcode == opcode; });
}

const Command& find(const std::vector<Command>& commands, std::uint8_t opcode,
                    std::uint32_t handle) {
  const auto found = std::find_if(commands.begin(), commands.end(),
      [=](const Command& command) {
        return command.opcode == opcode && command.handle == handle;
      });
  assert(found != commands.end());
  return *found;
}

void expect_frame_envelope(const std::vector<Command>& commands) {
  assert(commands.size() >= 3);
  assert(commands.front().opcode == 3 && commands.front().handle == 0);
  const auto& begin_path = commands[commands.size() - 2];
  assert(begin_path.opcode == 14 && begin_path.handle == 0);
  assert(commands.back().opcode == 4 && commands.back().handle == 0);
}

void expect_surface(const std::vector<Command>& commands, std::uint32_t surface,
                     std::uint32_t size, std::array<std::uint8_t, 3> color) {
  const auto& created = find(commands, 0, surface);
  assert((created.dimensions == std::array<std::uint32_t, 2>{size, size}));
  assert(created.option == 3);
  const auto index = static_cast<std::size_t>(&created - commands.data());
  constexpr std::array<std::uint8_t, 10> setup{0, 2, 25, 33, 46, 42, 52, 17, 3, 21};
  assert(index + setup.size() <= commands.size());
  for (std::size_t offset = 0; offset < setup.size(); ++offset) {
    assert(commands[index + offset].opcode == setup[offset]);
    assert(commands[index + offset].handle == surface);
  }
  assert(commands[index + 1].option == 1);
  assert(commands[index + 2].values[0] == 1.0f);
  assert(commands[index + 3].values[0] == 1.0f);
  assert(commands[index + 4].values[0] == 10.0f);
  assert(commands[index + 5].values[0] == 10.0f);
  assert(commands[index + 6].option == 1);
  assert(commands[index + 9].color == color);
  const auto& fill = find(commands, 10, surface);
  assert(fill.resource == 0 && fill.option == 1);
  const auto fill_index = static_cast<std::size_t>(&fill - commands.data());
  assert(commands[fill_index + 1].opcode == 14);
  assert(commands[fill_index + 1].handle == surface);
  assert(commands[fill_index + 2].opcode == 4);
  assert(commands[fill_index + 2].handle == surface);
}

void expect_composite(const Command& command, std::uint32_t surface, float size) {
  assert(command.opcode == 36 && command.handle == 0 && command.resource == surface);
  assert((command.values == std::array<float, 8>{
      0.0f, 0.0f, size, size, -60.0f, -60.0f, 120.0f, 120.0f}));
}

void initial_frame_and_reuse() {
  reset_web_renderer();
  WebAnimationState animation{};
  const auto& first = render_web_frame(
      animation, 0.0f, 50.0f, 0.8, 0, true, false, 0.0f, 0.0f);
  const auto* descriptor = &first;
  const auto* storage = first.data;
  const std::vector<std::uint8_t> initial_bytes(first.data, first.data + first.bytes);
  const auto commands = decode(first);
  expect_frame_envelope(commands);
  expect_surface(commands, 1, 132, {255, 255, 255});
  assert(find(commands, 25, 0).values[0] == 0.4f);
  assert(count(commands, 0) == 1 && count(commands, 61) == 1);
  assert(find(commands, 61, 0).resource == 0);
  assert(count(commands, 63) && count(commands, 64) && count(commands, 68) &&
      count(commands, 70));
  for (const auto& command : commands) {
    if (command.opcode == 63 || command.opcode == 64 || command.opcode == 68 ||
        command.opcode == 70) {
      assert(command.handle == 0);
      for (const auto coordinate : command.values) assert(std::isfinite(coordinate));
    }
  }
  assert(count(commands, 6) == 1);
  const auto& surface_matrix = find(commands, 6, 1);
  assert((surface_matrix.values == std::array<float, 8>{
      1.1f, 0.0f, 0.0f, 1.1f, 66.0f, 66.0f, 0.0f, 0.0f}));
  expect_composite(find(commands, 36, 0), 1, 132.0f);

  const auto& reused = render_web_frame(
      animation, 0.0f, 50.0f, 0.8, 0, true, false, 0.0f, 0.0f);
  assert(&reused == descriptor && reused.data == storage);
  const auto second = decode(reused);
  assert(second.size() == 5);
  expect_frame_envelope(second);
  assert(second[1].opcode == 25 && second[1].values[0] == 0.4f);
  expect_composite(second[2], 1, 132.0f);
  assert(!count(second, 0) && !count(second, 61));

  const auto positioned = decode(render_web_frame(
      animation, 0.0f, 50.0f, 0.8, 0, true, false, 12.0f, -8.0f));
  assert(positioned.size() == 6 && count(positioned, 6) == 1);
  assert((find(positioned, 6, 0).values == std::array<float, 8>{
      1.0f, 0.0f, 0.0f, 1.0f, 12.0f, -8.0f, 0.0f, 0.0f}));
  const auto zero_position = decode(render_web_frame(
      animation, 0.0f, 50.0f, 0.8, 0, true, false, -0.0f, -0.0f));
  assert(!count(zero_position, 6));

  reset_web_renderer();
  assert(descriptor->bytes == 0 && descriptor->data == nullptr);
  reset_web_renderer();
  animation = {};
  const auto& restarted = render_web_frame(
      animation, 0.0f, 50.0f, 0.8, 0, true, false, 0.0f, 0.0f);
  assert(restarted.bytes == initial_bytes.size());
  assert(std::equal(initial_bytes.begin(), initial_bytes.end(), restarted.data));
}

void color_cache_and_overlay() {
  reset_web_renderer();
  WebAnimationState animation{};
  render_web_frame(animation, 0.0f, 50.0f, 1.0, 0, true, false, 0.0f, 0.0f);
  const auto colored = decode(render_web_frame(
      animation, 0.0f, 50.0f, 1.0, 1, true, false, 0.0f, 0.0f));
  expect_surface(colored, 2, 132, {255, 236, 133});
  assert(count(colored, 0) == 1 && !count(colored, 61));
  expect_composite(find(colored, 36, 0), 2, 132.0f);

  const auto overlay = decode(render_web_frame(
      animation, 0.0f, 50.0f, 1.0, 3, true, false, 4.0f, -2.0f));
  expect_frame_envelope(overlay);
  expect_surface(overlay, 3, 132, {41, 242, 229});
  assert(count(overlay, 0) == 1 && count(overlay, 36) == 2 && !count(overlay, 61));
  assert(std::count_if(overlay.begin(), overlay.end(), [](const Command& command) {
    return command.opcode == 6 && command.handle == 0;
  }) == 1);
  std::vector<Command> composites;
  std::vector<float> root_alpha;
  for (const auto& command : overlay) {
    if (command.opcode == 36) composites.push_back(command);
    if (command.opcode == 25 && command.handle == 0) {
      root_alpha.push_back(command.values[0]);
    }
  }
  expect_composite(composites[0], 2, 132.0f);
  expect_composite(composites[1], 3, 132.0f);
  assert((root_alpha == std::vector<float>{0.5f, 0.125f}));

  const auto enlarged = decode(render_web_frame(
      animation, 0.0f, 100.0f, 1.0, 0, true, false, 0.0f, 0.0f));
  expect_surface(enlarged, 4, 264, {255, 255, 255});
  assert(count(enlarged, 0) == 1 && !count(enlarged, 61));
  expect_composite(find(enlarged, 36, 0), 4, 264.0f);
  const auto returned = decode(render_web_frame(
      animation, 0.0f, 50.0f, 1.0, 0, true, false, 0.0f, 0.0f));
  assert(!count(returned, 0) && !count(returned, 61));
  expect_composite(find(returned, 36, 0), 1, 132.0f);
}

void hidden_and_exceptional_frames() {
  reset_web_renderer();
  WebAnimationState animation{};
  const auto hidden = decode(render_web_frame(
      animation, 0.0f, 0.0f, 1.0, 3, true, false, 20.0f, 10.0f));
  expect_frame_envelope(hidden);
  assert(!count(hidden, 0) && !count(hidden, 61) && !count(hidden, 6) &&
      !count(hidden, 36));
  const auto visible = decode(render_web_frame(
      animation, 0.0f, 50.0f, 1.0, 0, true, false, 0.0f, 0.0f));
  assert(find(visible, 0, 1).dimensions[0] == 132 && count(visible, 61) == 1);

  for (const auto radius : {std::numeric_limits<float>::infinity(),
           -std::numeric_limits<float>::infinity(),
           std::numeric_limits<float>::quiet_NaN()}) {
    reset_web_renderer();
    animation = {};
    const auto exceptional = decode(render_web_frame(
        animation, 0.0f, radius, 1.0, 0, true, false, 0.0f, 0.0f));
    expect_surface(exceptional, 1, 1, {255, 255, 255});
    assert(count(exceptional, 6) == 2 && count(exceptional, 36) == 1);
    for (const auto& command : exceptional) {
      if (command.opcode != 6) continue;
      for (std::size_t index = 0; index < 6; ++index) {
        assert(std::isnan(command.values[index]));
      }
    }
  }

  reset_web_renderer();
  animation = {};
  const auto negative = decode(render_web_frame(
      animation, 0.0f, -50.0f, 1.0, 0, true, false, -0.0f, -0.0f));
  const auto& reflected = find(negative, 6, 0);
  assert(reflected.values[0] == -1.0f && reflected.values[3] == -1.0f);
  for (const auto index : {1, 2, 4, 5}) {
    assert(std::bit_cast<std::uint32_t>(reflected.values[index]) == 0);
  }

  reset_web_renderer();
  animation = {};
  animation.progress = 2.0f;
  const auto complete = decode(render_web_frame(
      animation, 0.0f, 25.0f, 1.5, 0, false, true, 0.0f, 0.0f));
  assert(std::none_of(complete.begin(), complete.end(), [](const Command& command) {
    return command.opcode == 25 && command.handle == 0;
  }));
}

void exported_lifecycle_and_reserved_path() {
  web_render_reset();
  WebAnimationState animation{};
  const auto* stream = web_render_frame(
      &animation, 0.0f, 50.0f, 1.0, 0x103, 2, 0, 0.0f, 0.0f);
  assert(stream && stream->bytes && stream->data);
  const auto commands = decode(*stream);
  assert(count(commands, 0) == 2 && count(commands, 36) == 2 &&
      count(commands, 61) == 1);
  web_render_reset();
  assert(stream->bytes == 0 && stream->data == nullptr);

  static CanvasCommands paths;
  paths.reset();
  paths.create_path(0);
  assert(paths.create_path() == 1);
  auto path_commands = decode({static_cast<std::uint32_t>(paths.command_size()),
      reinterpret_cast<const std::uint8_t*>(paths.command_data())});
  assert(path_commands.size() == 2 && path_commands[0].opcode == 61 &&
      path_commands[0].handle == 0 && path_commands[1].handle == 1);
  paths.clear();
  assert(paths.create_path() == 2);
  paths.reset();
  paths.create_path(0);
  assert(paths.create_path() == 1);
}

}  // namespace

int main() {
  initial_frame_and_reuse();
  color_cache_and_overlay();
  hidden_and_exceptional_frames();
  exported_lifecycle_and_reserved_path();
}

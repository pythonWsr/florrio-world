#include "ui/home_toolbar_icons.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <vector>

using florr::client::input::Affine;
using florr::client::render::CanvasCommands;
using florr::client::ui::SettingsIconInput;
using florr::client::ui::SettingsIconPathVerb;
using florr::client::ui::SettingsIconState;
using florr::client::ui::ToolbarIconColorState;
using florr::client::ui::ToolbarIconContext;
using florr::client::ui::release_settings_toolbar_icon;
using florr::client::ui::render_settings_toolbar_icon;
using florr::client::ui::settings_icon_path;
using florr::client::ui::toolbar_icon_white_color;

namespace {

constexpr Affine identity{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};

class Reader {
 public:
  explicit Reader(std::span<const std::byte> bytes) : bytes_(bytes) {}

  template <class T>
  T read() {
    assert(cursor_ + sizeof(T) <= bytes_.size());
    T value{};
    std::memcpy(&value, bytes_.data() + cursor_, sizeof(T));
    cursor_ += sizeof(T);
    return value;
  }

  bool empty() const noexcept { return cursor_ == bytes_.size(); }

 private:
  std::span<const std::byte> bytes_;
  std::size_t cursor_{};
};

struct Command {
  std::uint8_t opcode{};
  std::uint32_t target{};
  Affine values{};
  std::array<std::uint8_t, 3> color{};
  std::uint32_t path{};
  std::uint8_t rule{};
};

std::vector<Command> decode(const CanvasCommands& commands) {
  Reader reader(commands.command_bytes());
  std::vector<Command> result;
  while (!reader.empty()) {
    Command command{.opcode = reader.read<std::uint8_t>(),
                    .target = reader.read<std::uint32_t>()};
    switch (command.opcode) {
      case 21:
        for (auto& channel : command.color) {
          channel = reader.read<std::uint8_t>();
        }
        break;
      case 6:
      case 69:
        for (auto& value : command.values) value = reader.read<float>();
        break;
      case 63:
      case 64:
        command.values[0] = reader.read<float>();
        command.values[1] = reader.read<float>();
        break;
      case 10:
        command.path = reader.read<std::uint32_t>();
        command.rule = reader.read<std::uint8_t>();
        break;
      case 61:
      case 62:
      case 70:
        break;
      default:
        assert(false);
    }
    result.push_back(command);
  }
  return result;
}

std::size_t count(const std::vector<Command>& commands, std::uint8_t opcode) {
  std::size_t result = 0;
  for (const auto& command : commands) result += command.opcode == opcode;
  return result;
}

void assert_matrix(const Affine& actual, const Affine& expected,
                   float tolerance = 0.00001f) {
  for (std::size_t index = 0; index < actual.size(); ++index) {
    assert(std::abs(actual[index] - expected[index]) <= tolerance);
  }
}

struct Fixture {
  std::unique_ptr<CanvasCommands> commands =
      std::make_unique<CanvasCommands>();
  ToolbarIconContext context{.id = 7};
  SettingsIconState state;

  void draw(const SettingsIconInput& input = {.size = 60.0f}) {
    render_settings_toolbar_icon(*commands, context, state, input);
  }
};

void path_identity() {
  const auto path = settings_icon_path();
  assert(path.size() == 56);
  assert(path.front().verb == SettingsIconPathVerb::move);
  assert(path.front().coordinates[0] == 15.0f);
  assert(path.front().coordinates[1] == 6.0f);
  assert(path[1].verb == SettingsIconPathVerb::line);
  assert(path[2].verb == SettingsIconPathVerb::cubic);
  assert(path[2].coordinates[0] == 13.586f);
  assert(path[49].verb == SettingsIconPathVerb::close);
  assert(path[50].verb == SettingsIconPathVerb::move);
  assert(path.back().verb == SettingsIconPathVerb::close);
  std::uint64_t hash = 14695981039346656037ull;
  for (const auto& command : path) {
    const auto mix = [&hash](std::uint8_t byte) {
      hash ^= byte;
      hash *= 1099511628211ull;
    };
    const auto original_verb =
        command.verb == SettingsIconPathVerb::cubic
            ? std::uint8_t{4}
            : command.verb == SettingsIconPathVerb::close
                  ? std::uint8_t{5}
                  : static_cast<std::uint8_t>(command.verb);
    mix(original_verb);
    const std::size_t coordinate_count =
        command.verb == SettingsIconPathVerb::move ||
                command.verb == SettingsIconPathVerb::line
            ? 2
            : command.verb == SettingsIconPathVerb::cubic ? 6 : 0;
    for (std::size_t index = 0; index < coordinate_count; ++index) {
      const auto coordinate = command.coordinates[index];
      assert(std::isfinite(coordinate));
      const auto bits = std::bit_cast<std::uint32_t>(coordinate);
      mix(static_cast<std::uint8_t>(bits));
      mix(static_cast<std::uint8_t>(bits >> 8));
      mix(static_cast<std::uint8_t>(bits >> 16));
      mix(static_cast<std::uint8_t>(bits >> 24));
    }
  }
  assert(hash == 0x92ada45ae6c97ee8ull);
}

void color_modulation() {
  assert((toolbar_icon_white_color({}) ==
          std::array<std::uint8_t, 3>{255, 255, 255}));
  assert((toolbar_icon_white_color(
              ToolbarIconColorState{.grayscale = true}) ==
          std::array<std::uint8_t, 3>{254, 254, 254}));
  assert((toolbar_icon_white_color(
              ToolbarIconColorState{.tint = {10, 20, 30}, .tint_strength = 255}) ==
          std::array<std::uint8_t, 3>{10, 20, 30}));
  assert((toolbar_icon_white_color(
              ToolbarIconColorState{.tint = {255, 255, 255},
                                    .tint_strength = 1}) ==
          std::array<std::uint8_t, 3>{253, 253, 253}));
}

void decode_initial_draw() {
  Fixture fixture;
  fixture.draw();
  assert(fixture.state.path_emitted);
  assert(fixture.state.path_id == 1);
  assert(fixture.state.rotation_radians == 0.0);
  assert(fixture.context.matrix_dirty);
  assert(fixture.context.fill_dirty == 0);
  assert((fixture.context.fill_color ==
          std::array<std::uint8_t, 3>{255, 255, 255}));
  const auto commands = decode(*fixture.commands);
  assert(commands.size() == 60);
  assert(commands[0].opcode == 21);
  assert(commands[0].target == 7);
  assert(commands[0].color == fixture.context.fill_color);
  assert(commands[1].opcode == 61);
  assert(commands[1].target == fixture.state.path_id);
  std::size_t index = 2;
  for (const auto& path_command : settings_icon_path()) {
    const auto& command = commands[index++];
    const auto verb = path_command.verb;
    const auto opcode =
        verb == SettingsIconPathVerb::move
            ? 63
            : verb == SettingsIconPathVerb::line
                  ? 64
                  : verb == SettingsIconPathVerb::cubic ? 69 : 70;
    assert(command.opcode == opcode);
    assert(command.target == fixture.state.path_id);
    const std::size_t operands = opcode == 69 ? 6 : opcode == 70 ? 0 : 2;
    for (std::size_t operand = 0; operand < operands; ++operand) {
      assert(std::bit_cast<std::uint32_t>(command.values[operand]) ==
             std::bit_cast<std::uint32_t>(
                 path_command.coordinates[operand]));
    }
  }
  assert(commands[index].opcode == 6);
  assert(commands[index].target == 7);
  assert_matrix(commands[index++].values,
                {2.55f, 0.0f, 0.0f, 2.55f, -20.4f, -20.4f});
  assert(commands[index].opcode == 10);
  assert(commands[index].target == 7);
  assert(commands[index].path == fixture.state.path_id);
  assert(commands[index].rule == 1);
  assert_matrix(fixture.context.local_matrix,
                {2.55f, 0.0f, 0.0f, 2.55f, 0.0f, 0.0f});
}

void path_reuse_and_matrix_cache() {
  Fixture fixture;
  fixture.draw();
  const auto first_size = fixture.commands->command_size();
  const auto cached = fixture.context.cached_matrix;
  fixture.commands->clear();
  fixture.context.local_matrix = identity;
  fixture.draw();
  const auto commands = decode(*fixture.commands);
  assert(fixture.commands->command_size() < first_size);
  assert(commands.size() == 2);
  assert(commands[0].opcode == 21);
  assert(commands[1].opcode == 10);
  assert(commands[1].path == 1);
  assert(fixture.context.cached_matrix == cached);
  assert(fixture.context.matrix_dirty);
}

void transformed_context() {
  Fixture fixture;
  fixture.context.local_matrix = {2.0f, 3.0f, 5.0f, 7.0f, 11.0f, 13.0f};
  fixture.context.parent_matrix = {17.0f, 19.0f, 23.0f, 29.0f, 31.0f, 37.0f};
  fixture.context.compose = true;
  const auto parent = fixture.context.parent_matrix;
  fixture.draw();
  assert_matrix(fixture.context.local_matrix,
                {5.1f, 7.65f, 12.75f, 17.85f, 11.0f, 13.0f});
  assert_matrix(fixture.context.cached_matrix,
                {262.65f, 318.75f, 627.3f, 759.9f, -6602.6f, -8006.2f},
                0.001f);
  assert(fixture.context.parent_matrix == parent);
  assert(fixture.context.matrix_dirty);
  const auto commands = decode(*fixture.commands);
  assert(count(commands, 6) == 1);
  assert_matrix(commands[commands.size() - 2].values,
                fixture.context.cached_matrix);
}

void hovered_rotation_and_local_restore() {
  Fixture fixture;
  fixture.context.local_matrix = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
  fixture.context.parent_matrix = {20.0f, 30.0f, 40.0f, 50.0f, 60.0f, 70.0f};
  fixture.draw({.size = 30.0f, .delta_ms = 1000.0, .hovered = true});
  assert(fixture.state.rotation_radians == 1.0);
  const float scale = 1.275f;
  const float cosine = static_cast<float>(std::cos(1.0));
  const float sine = static_cast<float>(std::sin(1.0));
  const Affine expected{
      scale * cosine + 3.0f * scale * sine,
      2.0f * scale * cosine + 4.0f * scale * sine,
      3.0f * scale * cosine - scale * sine,
      4.0f * scale * cosine - 2.0f * scale * sine,
      5.0f,
      6.0f,
  };
  assert_matrix(fixture.context.local_matrix, expected);
  auto centered = expected;
  centered[4] += expected[0] * -8.0f + expected[2] * -8.0f;
  centered[5] += expected[1] * -8.0f + expected[3] * -8.0f;
  assert_matrix(fixture.context.cached_matrix, centered);
  assert(fixture.context.matrix_dirty);
}

void bitwise_matrix_cache() {
  Fixture fixture;
  fixture.context.cached_matrix = {-0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
  fixture.draw({.size = 0.0f});
  assert(count(decode(*fixture.commands), 6) == 1);
  assert(std::bit_cast<std::uint32_t>(fixture.context.cached_matrix[0]) == 0);
  fixture.commands->clear();
  fixture.context.local_matrix = identity;
  fixture.draw({.size = 0.0f});
  assert(count(decode(*fixture.commands), 6) == 0);
}

void path_lifecycle() {
  Fixture fixture;
  fixture.draw();
  SettingsIconState second;
  ToolbarIconContext second_context{.id = 9};
  fixture.commands->clear();
  render_settings_toolbar_icon(*fixture.commands, second_context, second,
                               {.size = 60.0f});
  assert(second.path_id == 2);
  assert(count(decode(*fixture.commands), 61) == 1);
  fixture.commands->clear();
  release_settings_toolbar_icon(*fixture.commands, fixture.state);
  const auto released = decode(*fixture.commands);
  assert(released.size() == 1);
  assert(released[0].opcode == 62);
  assert(released[0].target == 1);
  assert(!fixture.state.path_emitted);
  assert(fixture.state.path_id == 0);
  assert(fixture.state.rotation_radians == 0.0);
  fixture.commands->clear();
  release_settings_toolbar_icon(*fixture.commands, fixture.state);
  assert(fixture.commands->command_size() == 0);
  fixture.context.local_matrix = identity;
  fixture.draw();
  assert(fixture.state.path_id == 1);
  fixture.commands->reset();
  fixture.state.reset();
  second.reset();
  fixture.context.local_matrix = identity;
  fixture.context.cached_matrix = identity;
  fixture.draw();
  assert(fixture.state.path_id == 1);
  assert(count(decode(*fixture.commands), 61) == 1);
}

double advance_rotation(double initial, double delta_ms, bool hovered) {
  Fixture fixture;
  fixture.state.rotation_radians = initial;
  fixture.draw({.size = 60.0f, .delta_ms = delta_ms, .hovered = hovered});
  return fixture.state.rotation_radians;
}

void animation_edge_cases() {
  constexpr double rate = 0x1.b6b7d3a7ff01ep-7;
  const double weight = -std::expm1(16.0 * -rate);
  assert(advance_rotation(1.0, 16.0, false) == -weight + 1.0);
  assert(advance_rotation(1.0, 0.0, false) == 1.0);
  assert(advance_rotation(1.0, -16.0, false) == 1.0);
  assert(advance_rotation(1.0, 1e-18, false) == std::nextafter(1.0, 0.0));
  assert(advance_rotation(1.0, 1000.0, true) == 2.0);
  assert(advance_rotation(1.0, -1000.0, true) == 0.0);
  const auto infinity = std::numeric_limits<double>::infinity();
  assert(advance_rotation(1.0, infinity, false) == 0.0);
  assert(advance_rotation(1.0, -infinity, false) == 1.0);
  assert(std::isinf(advance_rotation(1.0, infinity, true)));
  assert(std::isnan(advance_rotation(
      1.0, std::numeric_limits<double>::quiet_NaN(), false)));
}

}  // namespace

int main() {
  path_identity();
  color_modulation();
  decode_initial_draw();
  path_reuse_and_matrix_cache();
  transformed_context();
  hovered_rotation_and_local_restore();
  bitwise_matrix_cache();
  path_lifecycle();
  animation_edge_cases();
}

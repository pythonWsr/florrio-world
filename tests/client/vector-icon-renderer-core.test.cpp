#include "render/vector_icon_renderer.hpp"

#include <algorithm>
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

namespace {

using florr::client::input::Affine;
using florr::client::render::CanvasCommands;
using florr::client::render::CompositeOperation;
using florr::client::render::FillRule;
using florr::client::render::VectorIconDrawContext;
using florr::client::render::VectorIconPathCommand;
using florr::client::render::VectorIconPathVerb;
using florr::client::render::VectorIconRenderer;

constexpr std::array<VectorIconPathCommand, 5> geometry{{
    {VectorIconPathVerb::move, {0, 0}},
    {VectorIconPathVerb::line, {512, 0}},
    {VectorIconPathVerb::quadratic, {512, 256, 256, 512}},
    {VectorIconPathVerb::cubic, {128, 512, 0, 128, 0, 0}},
    {VectorIconPathVerb::close, {}},
}};
constexpr Affine identity{1, 0, 0, 1, 0, 0};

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
  std::uint32_t source{};
  std::uint32_t width{};
  std::uint32_t height{};
  std::uint8_t option{};
  std::array<std::uint8_t, 3> color{};
  std::array<float, 8> values{};
};

std::vector<Command> decode(const CanvasCommands& commands) {
  Reader reader(commands.command_bytes());
  std::vector<Command> result;
  while (!reader.empty()) {
    Command value{.opcode = reader.read<std::uint8_t>(),
                  .target = reader.read<std::uint32_t>()};
    std::size_t scalars{};
    switch (value.opcode) {
      case 0:
        value.width = reader.read<std::uint32_t>();
        value.height = reader.read<std::uint32_t>();
        value.option = reader.read<std::uint8_t>();
        break;
      case 2:
      case 50:
      case 52:
        value.option = reader.read<std::uint8_t>();
        break;
      case 10:
        value.source = reader.read<std::uint32_t>();
        value.option = reader.read<std::uint8_t>();
        break;
      case 21:
        for (auto& channel : value.color) channel = reader.read<std::uint8_t>();
        break;
      case 25:
      case 33:
      case 42:
      case 46:
        scalars = 1;
        break;
      case 34:
        value.source = reader.read<std::uint32_t>();
        scalars = 2;
        break;
      case 36:
        value.source = reader.read<std::uint32_t>();
        scalars = 8;
        break;
      case 63:
      case 64:
        scalars = 2;
        break;
      case 19:
      case 68:
        scalars = 4;
        break;
      case 6:
      case 69:
        scalars = 6;
        break;
      case 1:
      case 3:
      case 4:
      case 14:
      case 17:
      case 61:
      case 62:
      case 70:
        break;
      default:
        assert(false && "Unexpected vector-icon command");
    }
    for (std::size_t index = 0; index < scalars; ++index) {
      value.values[index] = reader.read<float>();
    }
    result.push_back(value);
  }
  return result;
}

std::size_t count(std::span<const Command> commands, std::uint8_t opcode) {
  return static_cast<std::size_t>(std::count_if(
      commands.begin(), commands.end(),
      [opcode](const Command& command) { return command.opcode == opcode; }));
}

void same_matrix(const Affine& actual, const Affine& expected) {
  for (std::size_t index = 0; index < actual.size(); ++index) {
    assert(std::bit_cast<std::uint32_t>(actual[index]) ==
           std::bit_cast<std::uint32_t>(expected[index]));
  }
}

struct Fixture {
  std::unique_ptr<CanvasCommands> commands = std::make_unique<CanvasCommands>();
  VectorIconRenderer renderer{{geometry, FillRule::nonzero}};
  VectorIconDrawContext context{.surface = 7};
};

void first_raster_and_reuse() {
  Fixture fixture;
  const auto selection = fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(selection.drawable && selection.created && selection.surface == 1);
  assert(selection.raster.density == 1.1f);
  assert(selection.raster.width == 564 && selection.raster.height == 564);
  assert(fixture.renderer.entries().size() == 1);
  same_matrix(fixture.context.local, identity);
  same_matrix(fixture.context.cached_matrix, identity);
  assert(fixture.context.matrix_dirty);

  const auto commands = decode(*fixture.commands);
  constexpr std::array<std::uint8_t, 22> opcodes{
      0, 2, 25, 33, 46, 42, 52, 17, 3, 21, 61,
      63, 64, 68, 69, 70, 6, 10, 14, 4, 36, 0};
  assert(commands.size() == opcodes.size() - 1);
  for (std::size_t index = 0; index < commands.size(); ++index) {
    assert(commands[index].opcode == opcodes[index]);
    assert(commands[index].target ==
           (index == commands.size() - 1 ? 7u : 1u));
  }
  assert(commands[0].width == 564 && commands[0].height == 564);
  assert(commands[0].option == 3);
  assert(commands[1].option == 1 && commands[6].option == 1);
  assert(commands[2].values[0] == 1 && commands[3].values[0] == 1);
  assert(commands[4].values[0] == 10 && commands[5].values[0] == 10);
  assert((commands[9].color == std::array<std::uint8_t, 3>{255, 255, 255}));
  assert(commands[17].source == 1 && commands[17].option == 1);
  const auto& draw = commands.back();
  assert(draw.source == selection.surface);
  assert((draw.values == std::array<float, 8>{
      0, 0, 512 * 1.1f, 512 * 1.1f, 0, 0, 512, 512}));

  fixture.commands->clear();
  const auto reused =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(reused.drawable && !reused.created && reused.surface == 1);
  const auto second = decode(*fixture.commands);
  assert(second.size() == 1 && second[0].opcode == 36);
  assert(second[0].source == 1);
}

void distinct_parent_matrices_and_local_restore() {
  Fixture fixture;
  fixture.context.local = {2, 3, 4, 5, 30, 40};
  fixture.context.parent = {11, 13, 17, 19, 23, 29};
  fixture.context.density_parent = {6, 7, 8, 9, 100, 200};
  fixture.context.compose = true;
  const auto local = fixture.context.local;
  const auto parent = fixture.context.parent;
  const auto selection =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(selection.raster.density == 80.3f);
  assert(selection.raster.width == 41114);
  same_matrix(fixture.context.local, local);
  same_matrix(fixture.context.parent, parent);
  same_matrix(fixture.context.cached_matrix, {73, 83, 129, 147, 1033, 1179});
  assert(fixture.context.matrix_dirty);
  const auto commands = decode(*fixture.commands);
  assert(count(commands, 6) == 2);
  assert(commands[commands.size() - 2].opcode == 6);
  fixture.commands->clear();
  fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(count(decode(*fixture.commands), 6) == 0);
}

void grayscale_has_its_own_raster_and_shared_path() {
  Fixture fixture;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  fixture.commands->clear();
  fixture.context.grayscale = true;
  const auto gray =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(gray.created && gray.surface == 2);
  assert(fixture.renderer.entries().size() == 2);
  const auto commands = decode(*fixture.commands);
  assert(count(commands, 61) == 0 && count(commands, 63) == 0);
  const auto fill = std::find_if(commands.begin(), commands.end(),
      [](const Command& value) { return value.opcode == 21; });
  assert(fill != commands.end());
  assert((fill->color == std::array<std::uint8_t, 3>{254, 254, 254}));
  fixture.commands->clear();
  fixture.context.grayscale = false;
  const auto reused =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(!reused.created && reused.surface == 1);
  assert(decode(*fixture.commands).size() == 1);
}

void tint_and_composite_restore() {
  Fixture fixture;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  fixture.commands->clear();
  fixture.context.tint = {64, 32, 200};
  fixture.context.tint_strength = 128;
  fixture.context.composite = CompositeOperation::overlay;
  const auto selection =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(!selection.created);
  const auto commands = decode(*fixture.commands);
  constexpr std::array<std::uint8_t, 17> opcodes{
      50, 0, 2, 25, 33, 46, 42, 52, 17,
      34, 50, 25, 21, 19, 36, 1, 50};
  assert(commands.size() == opcodes.size());
  for (std::size_t index = 0; index < opcodes.size(); ++index) {
    assert(commands[index].opcode == opcodes[index]);
  }
  assert(commands.front().target == 7 && commands.front().option == 0);
  assert(commands[1].target == 2 && commands[1].option == 2);
  assert(commands[9].target == 2 && commands[9].source == 1);
  assert(commands[10].target == 2 && commands[10].option == 2);
  assert(commands[11].values[0] == static_cast<float>(128.0 / 255.0));
  assert((commands[12].color == std::array<std::uint8_t, 3>{127, 63, 255}));
  assert((commands[13].values == std::array<float, 8>{
      0, 0, 564, 564, 0, 0, 0, 0}));
  assert(commands[14].target == 7 && commands[14].source == 2);
  assert(commands[15].target == 2);
  assert(commands.back().target == 7 && commands.back().option == 13);
  assert(fixture.context.composite == CompositeOperation::overlay);
  same_matrix(fixture.context.local, identity);
  assert(fixture.renderer.entries().size() == 1);

  fixture.commands->clear();
  fixture.context.composite = CompositeOperation::source_over;
  fixture.context.tint_strength = 255;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  const auto opaque = decode(*fixture.commands);
  assert(opaque[0].opcode == 0 && opaque[0].target == 2);
  assert(count(opaque, 25) == 1);
  const auto color = std::find_if(opaque.begin(), opaque.end(),
      [](const Command& value) { return value.opcode == 21; });
  assert(color != opaque.end() && color->color == fixture.context.tint);
}

void mode_invalidation_and_release() {
  Fixture fixture;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  fixture.commands->clear();
  fixture.renderer.draw(*fixture.commands, fixture.context, true);
  auto commands = decode(*fixture.commands);
  assert(commands.front().opcode == 1 && commands.front().target == 1);
  assert(commands[1].opcode == 0 && commands[1].target == 1);
  assert(count(commands, 61) == 0);
  assert(fixture.renderer.entries().size() == 1);

  fixture.commands->clear();
  fixture.commands->release_surface(1);
  fixture.renderer.invalidate_surface(1);
  fixture.renderer.draw(*fixture.commands, fixture.context, true);
  commands = decode(*fixture.commands);
  assert(count(commands, 1) == 1 && commands.front().opcode == 1);
  assert(commands[1].opcode == 0 && commands[1].target == 1);
  assert(fixture.renderer.entries().size() == 1);

  fixture.commands->clear();
  fixture.renderer.release(*fixture.commands);
  commands = decode(*fixture.commands);
  assert(commands.size() == 2);
  assert(commands[0].opcode == 1 && commands[0].target == 1);
  assert(commands[1].opcode == 62 && commands[1].target == 1);
  assert(fixture.renderer.entries().empty());
  fixture.commands->clear();
  fixture.renderer.release(*fixture.commands);
  assert(fixture.commands->command_size() == 0);
  fixture.renderer.draw(*fixture.commands, fixture.context, true);
  commands = decode(*fixture.commands);
  assert(commands.front().opcode == 0 && commands.front().target == 1);
  assert(count(commands, 61) == 1);

  fixture.commands->reset();
  fixture.renderer.reset();
  fixture.renderer.draw(*fixture.commands, fixture.context);
  commands = decode(*fixture.commands);
  assert(commands.front().opcode == 0 && commands.front().target == 1);
  assert(count(commands, 61) == 1);
}

void skip_is_before_context_mutation() {
  Fixture fixture;
  fixture.context.local = {0, 0, 0, 0, -0.0f, 17};
  fixture.context.composite = CompositeOperation::copy;
  fixture.context.matrix_dirty = false;
  const auto local = fixture.context.local;
  const auto selection =
      fixture.renderer.draw(*fixture.commands, fixture.context);
  assert(!selection.drawable && !selection.created);
  assert(fixture.commands->command_size() == 0);
  assert(fixture.renderer.entries().empty());
  same_matrix(fixture.context.local, local);
  assert(!fixture.context.matrix_dirty);
  assert(fixture.context.composite == CompositeOperation::copy);

  fixture.context.local = identity;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  fixture.commands->clear();
  fixture.context.local.fill(0);
  fixture.renderer.draw(*fixture.commands, fixture.context, true);
  const auto commands = decode(*fixture.commands);
  assert(commands.size() == 1 && commands[0].opcode == 1);
  assert(fixture.renderer.entries().empty());
}

void exceptional_affines_retain_nonfinite_operations() {
  Fixture fixture;
  fixture.context.local = {1, 0, 0, 1,
      std::numeric_limits<float>::infinity(), 0};
  const auto local = fixture.context.local;
  fixture.renderer.draw(*fixture.commands, fixture.context);
  same_matrix(fixture.context.local, local);
  assert(std::isnan(fixture.context.cached_matrix[0]));
  assert(std::isnan(fixture.context.cached_matrix[2]));
  assert(std::isnan(fixture.context.cached_matrix[4]));
}

}  // namespace

int main() {
  first_raster_and_reuse();
  distinct_parent_matrices_and_local_restore();
  grayscale_has_its_own_raster_and_shared_path();
  tint_and_composite_restore();
  mode_invalidation_and_release();
  skip_is_before_context_mutation();
  exceptional_affines_retain_nonfinite_operations();
}

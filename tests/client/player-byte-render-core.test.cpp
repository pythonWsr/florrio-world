#include "render/player_byte_core.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <span>

namespace {

using namespace florr::client::render;
using Matrix = std::array<float, 6>;
using Color = std::array<std::uint8_t, 3>;

constexpr Matrix identity{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
constexpr PlayerByteGeometry geometry{
    .outer_position = {12.25, -78.5},
    .inner_position = {-4.5, 9.75},
    .outer_scale = 0.25f,
    .inner_scale = 2.0f,
};

class Commands {
 public:
  explicit Commands(const CanvasCommands& commands)
      : bytes_(commands.command_bytes()) {}

  template <class T>
  T take() {
    assert(bytes_.size() >= sizeof(T));
    T result;
    std::memcpy(&result, bytes_.data(), sizeof(T));
    bytes_ = bytes_.subspan(sizeof(T));
    return result;
  }

  void context(std::uint8_t opcode, std::uint32_t id) {
    assert(take<std::uint8_t>() == opcode);
    assert(take<std::uint32_t>() == id);
  }

  void matrix(std::uint32_t id, const Matrix& expected) {
    context(6, id);
    for (const auto value : expected) {
      assert(take<std::uint32_t>() == std::bit_cast<std::uint32_t>(value));
    }
  }

  void arc(std::uint32_t id, const std::array<double, 2>& center,
           float radius, float start, float end) {
    context(31, id);
    assert(take<float>() == static_cast<float>(center[0]));
    assert(take<float>() == static_cast<float>(center[1]));
    assert(take<float>() == radius);
    assert(take<float>() == start);
    assert(take<float>() == end);
    assert(take<std::uint8_t>() == 0);
  }

  void color(std::uint32_t id, Color expected) {
    context(21, id);
    for (const auto value : expected) {
      const auto actual = take<std::uint8_t>();
      if (actual != value) {
        std::fprintf(stderr, "Color channel mismatch: %u != %u\n",
                     static_cast<unsigned>(actual), static_cast<unsigned>(value));
      }
      assert(actual == value);
    }
  }

  void finish() const { assert(bytes_.empty()); }

 private:
  std::span<const std::byte> bytes_;
};

PlayerByteContextState context() {
  return {
      .id = 0x89abcdefu,
      .local_matrix = identity,
      .cached_matrix = identity,
      .parent_matrix = identity,
      .fill_color = {99, 98, 97},
      .fill_dirty = 17,
  };
}

void check_draw(const CanvasCommands& commands, std::uint32_t id,
                float start, float end, Color outer_color,
                Color inner_color,
                std::optional<Matrix> matrix = std::nullopt) {
  Commands stream(commands);
  stream.context(14, id);
  if (matrix) stream.matrix(id, *matrix);
  stream.arc(
      id, geometry.outer_position,
      static_cast<float>(3.6 / static_cast<double>(geometry.outer_scale)),
      start, end);
  stream.color(id, outer_color);
  stream.context(8, id);
  stream.context(14, id);
  stream.arc(id, geometry.inner_position, 3.0f / geometry.inner_scale,
             start, end);
  stream.color(id, inner_color);
  stream.context(8, id);
  stream.finish();
  assert(commands.command_size() == (matrix ? 117 : 88));
}

void byte_shapes() {
  auto commands = std::make_unique<CanvasCommands>();
  constexpr float quarter_turn = 0x1.921fb6p+0f;
  constexpr float three_quarters = 0x1.2d97c8p+2f;
  constexpr float full_turn = 0x1.921fb6p+2f;
  struct Case {
    std::uint32_t value;
    float start;
    float end;
  };
  for (const auto test : {
           Case{0, 0.0f, full_turn},
           Case{9, quarter_turn, three_quarters},
           Case{10, -quarter_turn, quarter_turn},
           Case{255, 0.0f, full_turn},
           Case{265, quarter_turn, three_quarters},
           Case{266, -quarter_turn, quarter_turn},
       }) {
    auto state = context();
    commands->clear();
    render_player_byte_core(*commands, state, geometry, test.value,
                            {23, 127, 251});
    check_draw(*commands, state.id, test.start, test.end, {0, 0, 0},
               {23, 127, 251});
    assert(state.fill_color == Color({23, 127, 251}));
    assert(state.fill_dirty == 0);
    assert(!state.matrix_dirty);
    assert(state.local_matrix == identity && state.cached_matrix == identity);
  }
}

void matrix_cache() {
  auto commands = std::make_unique<CanvasCommands>();
  auto state = context();
  const Matrix local{2.0f, 3.0f, 5.0f, 7.0f, 11.0f, 13.0f};
  state.local_matrix = local;
  render_player_byte_core(*commands, state, geometry, 0, {1, 2, 3});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {1, 2, 3});
  assert(state.cached_matrix == identity);

  commands->clear();
  state.matrix_dirty = true;
  render_player_byte_core(*commands, state, geometry, 0, {1, 2, 3});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {1, 2, 3}, local);
  assert(!state.matrix_dirty && state.cached_matrix == local);

  commands->clear();
  state.matrix_dirty = true;
  render_player_byte_core(*commands, state, geometry, 0, {1, 2, 3});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {1, 2, 3});
  assert(!state.matrix_dirty && state.cached_matrix == local);

  commands->clear();
  state.matrix_dirty = true;
  state.compose = true;
  state.parent_matrix = {17.0f, 19.0f, 23.0f, 29.0f, 31.0f, 37.0f};
  const Matrix composed{103.0f, 125.0f, 246.0f, 298.0f, 517.0f, 623.0f};
  render_player_byte_core(*commands, state, geometry, 0, {1, 2, 3});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {1, 2, 3}, composed);
  assert(!state.matrix_dirty && state.cached_matrix == composed);
  assert(state.local_matrix == local && state.compose);
}

void bitwise_matrix_cache() {
  auto commands = std::make_unique<CanvasCommands>();
  auto state = context();
  state.matrix_dirty = true;
  state.cached_matrix[4] = -0.0f;
  render_player_byte_core(*commands, state, geometry, 0, {0, 0, 0});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {0, 0, 0}, identity);
  assert(!std::signbit(state.cached_matrix[4]));

  commands->clear();
  state.matrix_dirty = true;
  state.local_matrix[0] = std::bit_cast<float>(0x7fc01234u);
  state.cached_matrix = state.local_matrix;
  render_player_byte_core(*commands, state, geometry, 0, {0, 0, 0});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {0, 0, 0});
  assert(!state.matrix_dirty);

  commands->clear();
  state.matrix_dirty = true;
  state.local_matrix[0] = std::bit_cast<float>(0x7fc05678u);
  render_player_byte_core(*commands, state, geometry, 0, {0, 0, 0});
  check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f, {0, 0, 0},
             {0, 0, 0}, state.local_matrix);
  assert(std::bit_cast<std::uint32_t>(state.cached_matrix[0]) == 0x7fc05678u);
}

void colors_and_state() {
  auto commands = std::make_unique<CanvasCommands>();
  struct Case {
    bool grayscale;
    Color tint;
    std::uint8_t strength;
    Color source;
    Color outer;
    Color inner;
  };
  for (const auto test : {
           Case{true, {0, 0, 0}, 0, {23, 127, 251},
                {0, 0, 0}, {113, 113, 113}},
           Case{false, {0, 128, 255}, 255, {100, 200, 255},
                {0, 128, 255}, {0, 128, 255}},
           Case{false, {10, 20, 30}, 128, {100, 200, 255},
                {10, 20, 30}, {59, 119, 156}},
           Case{true, {10, 20, 30}, 128, {100, 200, 255},
                {10, 20, 30}, {100, 110, 120}},
       }) {
    auto state = context();
    state.grayscale = test.grayscale;
    state.tint = test.tint;
    state.tint_strength = test.strength;
    commands->clear();
    render_player_byte_core(*commands, state, geometry, 0, test.source);
    check_draw(*commands, state.id, 0.0f, 0x1.921fb6p+2f,
               test.outer, test.inner);
    assert(state.id == 0x89abcdefu);
    assert(state.grayscale == test.grayscale && state.tint == test.tint);
    assert(state.tint_strength == test.strength);
    assert(state.fill_color == test.inner && state.fill_dirty == 0);
    assert(state.local_matrix == identity && state.parent_matrix == identity);
  }
}

}  // namespace

int main() {
  byte_shapes();
  matrix_cache();
  bitwise_matrix_cache();
  colors_and_state();
}

#include "assets/tiles/grass_paths.hpp"
#include "browser/home_background.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

using namespace florr::client;

namespace {

struct Command {
  std::uint8_t opcode{};
  std::vector<std::uint32_t> words{};

  float scalar(std::size_t index) const noexcept {
    return std::bit_cast<float>(words[index]);
  }
};

std::vector<Command> decode(const render::CanvasCommands& commands) {
  const auto bytes = commands.command_bytes();
  std::vector<Command> decoded;
  std::size_t cursor = 0;
  while (cursor < bytes.size()) {
    Command command{std::to_integer<std::uint8_t>(bytes[cursor++])};
    std::size_t words = 0, trailing = 0;
    switch (command.opcode) {
      case 0:
        words = 3;
        trailing = 1;
        break;
      case 1:
      case 3:
      case 4:
      case 5:
      case 17:
      case 61:
      case 62:
      case 70:
        words = 1;
        break;
      case 2:
      case 50:
      case 52:
        words = 1;
        trailing = 1;
        break;
      case 6:
      case 69:
        words = 7;
        break;
      case 7:
      case 63:
      case 64:
        words = 3;
        break;
      case 10:
        words = 2;
        trailing = 1;
        break;
      case 21:
        words = 1;
        trailing = 3;
        break;
      case 25:
      case 33:
      case 42:
      case 46:
        words = 2;
        break;
      case 36:
        words = 10;
        break;
      case 68:
        words = 5;
        break;
      default:
        assert(false && "Unexpected background command");
    }
    assert(cursor + words * 4 + trailing <= bytes.size());
    command.words.resize(words);
    std::memcpy(command.words.data(), bytes.data() + cursor, words * 4);
    cursor += words * 4 + trailing;
    decoded.push_back(std::move(command));
  }
  return decoded;
}

std::size_t count(const std::vector<Command>& commands, std::uint8_t opcode) {
  return std::count_if(commands.begin(), commands.end(),
                       [=](const auto& command) {
                         return command.opcode == opcode;
                       });
}

const Command& last(const std::vector<Command>& commands,
                    std::uint8_t opcode) {
  const auto result = std::find_if(commands.rbegin(), commands.rend(),
                                   [=](const auto& command) {
                                     return command.opcode == opcode;
                                   });
  assert(result != commands.rend());
  return *result;
}

void original_variants() {
  // Unchanged original resource/selection functions, 18 fills per sample.
  constexpr std::array<std::array<std::uint8_t, 9>, 9> expected{{
      {{0, 2, 2, 0, 2, 3, 2, 3, 3}},
      {{3, 1, 1, 2, 1, 1, 2, 2, 0}},
      {{2, 3, 2, 2, 2, 1, 0, 3, 2}},
      {{1, 1, 3, 1, 1, 2, 0, 0, 0}},
      {{3, 1, 3, 1, 0, 0, 1, 3, 1}},
      {{2, 2, 2, 3, 2, 1, 2, 3, 3}},
      {{0, 1, 1, 0, 3, 2, 0, 2, 2}},
      {{2, 0, 1, 0, 2, 1, 0, 2, 3}},
      {{0, 0, 2, 0, 1, 0, 1, 3, 1}},
  }};
  for (std::int32_t y = -4; y <= 4; ++y)
    for (std::int32_t x = -4; x <= 4; ++x)
      assert(browser::HomeBackground::tile_variant(x, y) ==
             expected[y + 4][x + 4]);
}

void original_resources() {
  for (const auto tile : browser::assets::grass_tiles) {
    assert(tile.size() == 18);
    std::size_t paths = 0;
    for (const auto& shape : tile) paths += shape.path.size();
    assert(paths == 114);
    assert((tile[0].fill == std::array<std::uint8_t, 3>{30, 167, 97}));
  }
  assert(browser::assets::grass_sha256[0] ==
         "87a582c5511d6258e1d5a3c7f8a9f475bf3cdfe7d2bbfc4197404b984975926d");
  assert(browser::assets::grass_sha256[1] ==
         "05cb85d0f3c7ead72ff46a52125424020a87d3a297da2e59ffd49a48e48f9e37");
  assert(browser::assets::grass_sha256[2] ==
         "c5ae2f90434e25fe26722fac784943346c3b63ffef812a4101d422d5807f30b1");
  assert(browser::assets::grass_sha256[3] ==
         "87f7092df5c9140d0cba7bfe4f4bf9a4fe1dd0bd6bf77f8938401d1329da0b0c");
}

void original_motion() {
  struct Sample {
    double now;
    std::uint32_t y_bits;
  };
  constexpr std::array<Sample, 5> samples{{
      {1000, 0}, {1016, 1067701953}, {17000, 1102740110},
      {10000000, 3263831578u}, {-16000, 3267732789u},
  }};
  browser::HomeBackground background;
  background.set_time_origin(1000);
  for (const auto sample : samples) {
    background.advance(sample.now, 0);
    assert(std::bit_cast<std::uint32_t>(background.position().y) == sample.y_bits);
  }
}

void cache_lifecycle() {
  auto commands = std::make_unique<render::CanvasCommands>();
  browser::HomeBackground background;
  const ui::UiViewport viewport{{1280, 720}, {1829, 1029}, 0.7f};
  background.render(*commands, 0, viewport, 16, 16);
  auto decoded = decode(*commands);
  assert(count(decoded, 0) == 1);
  assert(count(decoded, 61) == 72);
  assert(count(decoded, 10) == 16 * 18);
  assert(background.rasterized_tiles() == 16);
  assert((background.cache_bounds() ==
          browser::HomeBackgroundBounds{-2, -2, 2, 2}));
  assert(background.cache_allocation().width == 2048);
  assert(background.cache_allocation().height == 2048);
  assert(background.position().x == 1.6f);
  assert(std::abs(background.position().y - 1.2799913f) < 0.000001f);
  const auto& composed = last(decoded, 36);
  assert(composed.words[0] == 0);
  assert(composed.scalar(6) == -111.0999755859375f);
  assert(composed.scalar(7) == -510.780029296875f);
  assert(composed.scalar(8) == 2048.0f);
  assert(composed.scalar(9) == 2048.0f);

  commands->clear();
  background.render(*commands, 0, viewport, 32, 16);
  decoded = decode(*commands);
  assert(count(decoded, 0) == 0);
  assert(count(decoded, 7) == 0);
  assert(count(decoded, 10) == 0);
  assert(count(decoded, 36) == 2);
  assert(background.rasterized_tiles() == 0);
  assert((background.cache_bounds() ==
          browser::HomeBackgroundBounds{-2, -1, 2, 2}));
  assert(background.cache_allocation().height == 2048);
  const auto& copied = *std::find_if(decoded.begin(), decoded.end(),
                                     [](const auto& command) {
                                       return command.opcode == 36;
                                     });
  assert(copied.words[0] == copied.words[1]);
  assert(copied.scalar(2) == 0);
  assert(copied.scalar(3) == 512);
  assert(copied.scalar(4) == 2048);
  assert(copied.scalar(5) == 1536);

  commands->clear();
  background.render(*commands, 0, viewport, 1118, 1086);
  decoded = decode(*commands);
  assert(count(decoded, 0) == 1);
  assert(count(decoded, 1) == 0);
  assert(count(decoded, 61) == 0);
  assert(background.rasterized_tiles() == 3);
  assert(background.cache_allocation().width == 2560);
  assert(background.cache_allocation().height == 1536);

  commands->clear();
  const ui::UiViewport narrow{{720, 720}, {1024, 1029}, 0.7f};
  background.render(*commands, 0, narrow, 1200, 0);
  assert(background.cache_allocation().width == 2560);
  assert(background.rasterized_tiles() == 0);
  commands->clear();
  const ui::UiViewport short_view{{720, 360}, {1024, 512}, 0.7f};
  background.render(*commands, 0, short_view, 2300, 0);
  decoded = decode(*commands);
  assert(count(decoded, 0) == 0);
  assert(count(decoded, 7) == 1);
  assert(background.cache_allocation().width == 1536);
  assert(background.cache_allocation().height == 1024);
  assert(background.rasterized_tiles() == 0);

  commands->clear();
  background.release(*commands);
  decoded = decode(*commands);
  assert(count(decoded, 62) == 72);
  assert(count(decoded, 1) == 2);
  commands->clear();
  background.release(*commands);
  assert(commands->command_size() == 0);
}

void stable_frames_and_invalid_extents() {
  auto commands = std::make_unique<render::CanvasCommands>();
  browser::HomeBackground background;
  const ui::UiViewport viewport{{1280, 720}, {1829, 1029}, 0.7f};
  background.render(*commands, 0, viewport, 100, 16);
  commands->clear();
  background.render(*commands, 0, viewport, 116, 16);
  const auto decoded = decode(*commands);
  assert(background.rasterized_tiles() == 0);
  assert(count(decoded, 0) == 0 && count(decoded, 61) == 0);
  assert(count(decoded, 36) == 1);
  commands->clear();
  background.render(*commands, 0, {{0, 0}, {0, 0}, 0.0f}, 132, 16);
  assert(commands->command_size() == 0);
  background.reset(*commands, 132);
  assert(background.position().x == 0);
  background.advance(132, 0);
  assert(background.position().y == 0);
}

}  // namespace

int main() {
  original_variants();
  original_resources();
  original_motion();
  cache_lifecycle();
  stable_frames_and_invalid_extents();
}

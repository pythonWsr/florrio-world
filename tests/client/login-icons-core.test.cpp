#include "browser/login_icons.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

using namespace florr::client;

namespace {

struct Command {
  std::uint8_t opcode{};
  std::uint32_t target{};
  std::uint32_t source{};
  std::uint32_t width{};
  std::uint32_t height{};
  std::uint8_t option{};
  std::array<float, 8> values{};
  std::array<std::uint8_t, 3> color{};
};

struct Reader {
  std::span<const std::byte> bytes;

  template <class T>
  T take() {
    assert(bytes.size() >= sizeof(T));
    T value{};
    std::memcpy(&value, bytes.data(), sizeof(T));
    bytes = bytes.subspan(sizeof(T));
    return value;
  }
};

std::vector<Command> decode(const render::CanvasCommands& commands) {
  Reader reader{commands.command_bytes()};
  std::vector<Command> result;
  while (!reader.bytes.empty()) {
    Command command{.opcode = reader.take<std::uint8_t>(),
                    .target = reader.take<std::uint32_t>()};
    std::size_t scalars{};
    switch (command.opcode) {
      case 0:
        command.width = reader.take<std::uint32_t>();
        command.height = reader.take<std::uint32_t>();
        command.option = reader.take<std::uint8_t>();
        break;
      case 2:
      case 45:
      case 52:
        command.option = reader.take<std::uint8_t>();
        break;
      case 10:
        command.source = reader.take<std::uint32_t>();
        command.option = reader.take<std::uint8_t>();
        break;
      case 21:
        for (auto& channel : command.color) channel = reader.take<std::uint8_t>();
        break;
      case 25:
      case 33:
      case 42:
      case 46:
        scalars = 1;
        break;
      case 36:
        command.source = reader.take<std::uint32_t>();
        scalars = 8;
        break;
      case 63:
      case 64:
        scalars = 2;
        break;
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
        assert(false && "Unexpected login icon command");
    }
    for (std::size_t index = 0; index < scalars; ++index)
      command.values[index] = reader.take<float>();
    result.push_back(command);
  }
  return result;
}

std::size_t count(std::span<const Command> commands, std::uint8_t opcode) {
  return static_cast<std::size_t>(std::count_if(
      commands.begin(), commands.end(),
      [opcode](const Command& command) { return command.opcode == opcode; }));
}

void check_geometry() {
  constexpr std::array<std::size_t, 5> counts{5, 29, 47, 44, 16};
  constexpr std::array<std::uint64_t, 5> hashes{
      0x429266b020482dacULL, 0xe660abfbb1afd50aULL, 0x2f357d8fc45cee76ULL,
      0x34f527628bbda68dULL, 0x1d1a042e27c8fc4eULL};
  auto commands = std::make_unique<render::CanvasCommands>();
  for (std::size_t index = 0; index < counts.size(); ++index) {
    const auto geometry = ui::login_icon_path(static_cast<ui::LoginIconPath>(index));
    assert(geometry.commands.size() == counts[index]);
    assert(geometry.fill_rule == render::FillRule::nonzero);
    commands->clear();
    const auto path = commands->create_path();
    render::append_vector_icon_path(*commands, path, geometry.commands);
    const auto decoded = decode(*commands);
    assert(decoded.size() == counts[index] + 1);
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    const auto digest = [&](std::uint8_t value) {
      hash = (hash ^ value) * 0x100000001b3ULL;
    };
    for (std::size_t command = 1; command < decoded.size(); ++command) {
      const auto& value = decoded[command];
      assert(value.target == path);
      digest(value.opcode);
      const auto coordinates = value.opcode == 70 ? 0 : value.opcode == 68 ? 4
                                                  : value.opcode == 69 ? 6 : 2;
      for (int coordinate = 0; coordinate < coordinates; ++coordinate) {
        const auto bits = std::bit_cast<std::uint32_t>(value.values[coordinate]);
        for (unsigned byte = 0; byte < 4; ++byte)
          digest(static_cast<std::uint8_t>(bits >> (byte * 8)));
      }
    }
    assert(hash == hashes[index]);
  }
  assert(ui::login_icon_path(static_cast<ui::LoginIconPath>(255)).commands.empty());
}

struct Draw {
  std::array<float, 6> transform{};
  std::array<std::uint8_t, 3> color{};
  std::uint32_t path{};
};

std::vector<Draw> fills(std::span<const Command> commands) {
  std::array<float, 6> transform{};
  std::array<std::uint8_t, 3> color{};
  std::vector<Draw> result;
  for (const auto& command : commands) {
    if (command.opcode == 6)
      std::copy_n(command.values.begin(), 6, transform.begin());
    if (command.opcode == 21) color = command.color;
    if (command.opcode == 10) {
      assert(command.option == 1);
      result.push_back({transform, color, command.source});
    }
  }
  return result;
}

void matrix(const std::array<float, 6>& actual,
            const std::array<float, 6>& expected) {
  for (std::size_t index = 0; index < actual.size(); ++index)
    assert(std::abs(actual[index] - expected[index]) < 0.000001f);
}

void drawing_and_lifetime() {
  auto commands = std::make_unique<render::CanvasCommands>();
  browser::LoginIconRenderer renderer;
  constexpr input::Affine identity{1, 0, 0, 1, 0, 0};
  assert(!renderer.draw_icon(*commands, 7, browser::TitleLoginAction::none, identity));
  assert(commands->command_bytes().empty());

  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::guest, identity);
  auto decoded = decode(*commands);
  auto drawn = fills(decoded);
  assert(drawn.size() == 2 && count(decoded, 61) == 2);
  for (const auto& draw : drawn) {
    matrix(draw.transform, {0.4f, 0, 0, 0.4f, 0, 0});
    assert((draw.color == std::array<std::uint8_t, 3>{23, 169, 33}));
  }
  assert(drawn[0].path != drawn[1].path);
  const auto join = std::find_if(decoded.begin(), decoded.end(),
      [](const Command& command) { return command.opcode == 45; });
  assert(join != decoded.end() && join->option == 1);
  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::guest, identity);
  assert(count(decode(*commands), 61) == 0);

  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::discord, identity);
  drawn = fills(decode(*commands));
  assert(drawn.size() == 1);
  matrix(drawn[0].transform,
         {0x1.cd8568p-7f, 0, 0, 0x1.cd8568p-7f, -0.5f, -0.38732394576072693f});
  assert((drawn[0].color == std::array<std::uint8_t, 3>{255, 255, 255}));

  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::apple, identity);
  drawn = fills(decode(*commands));
  assert(drawn.size() == 1);
  matrix(drawn[0].transform, {0.001f, 0, 0, 0.001f, -0.42100003361701965f, -0.5f});

  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::apple,
                     {1.5f, 0.25f, -0.5f, 1.25f, 10.125f, 20.75f});
  drawn = fills(decode(*commands));
  assert((drawn[0].transform == input::Affine{
      0.001500000013038516f, 0.0002500000118743628f,
      -0.0005000000237487257f, 0.0012500000884756446f,
      9.743499755859375f, 20.019750595092773f}));

  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::passkey, identity);
  decoded = decode(*commands);
  assert(count(decoded, 0) == 1 && count(decoded, 61) == 1);
  const auto surface = std::find_if(decoded.begin(), decoded.end(),
      [](const Command& command) { return command.opcode == 0; });
  assert(surface->width == 2 && surface->height == 2);
  const auto last_matrix = std::find_if(decoded.rbegin(), decoded.rend(),
      [](const Command& command) { return command.opcode == 6; });
  std::array<float, 6> transform{};
  std::copy_n(last_matrix->values.begin(), 6, transform.begin());
  matrix(transform, {1.0f / 512, 0, 0, 1.0f / 512, -0.5f, -0.5f});
  assert(count(decoded, 36) == 1);
  commands->clear();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::passkey, identity);
  decoded = decode(*commands);
  assert(count(decoded, 0) == 0 && count(decoded, 61) == 0);
  assert(count(decoded, 36) == 1);

  commands->clear();
  renderer.release(*commands);
  decoded = decode(*commands);
  assert(count(decoded, 1) == 1 && count(decoded, 62) == 5);
  commands->clear();
  renderer.release(*commands);
  assert(commands->command_bytes().empty());
  commands->reset();
  renderer.reset();
  renderer.draw_icon(*commands, 7, browser::TitleLoginAction::guest,
                     {14.7f, 0, 0, 14.7f, 570.705078125f, 315.4200134277344f});
  drawn = fills(decode(*commands));
  matrix(drawn[0].transform,
         {5.880000114440918f, 0, 0, 5.880000114440918f,
          570.705078125f, 315.4200134277344f});
}

}  // namespace

int main() {
  check_geometry();
  drawing_and_lifetime();
}

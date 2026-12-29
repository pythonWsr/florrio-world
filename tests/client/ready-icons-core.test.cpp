#include "render/canvas_commands.hpp"
#include "render/vector_icon_path.hpp"
#include "ui/ready_icon_paths.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>

namespace render = florr::client::render;
namespace ui = florr::client::ui;

namespace {

struct Reader {
  std::span<const std::byte> bytes;

  template <class T>
  T take() {
    static_assert(std::is_trivially_copyable_v<T>);
    assert(bytes.size() >= sizeof(T));
    T value;
    std::memcpy(&value, bytes.data(), sizeof(T));
    bytes = bytes.subspan(sizeof(T));
    return value;
  }
};

void geometry() {
  constexpr std::array<std::size_t, 2> counts{5, 29};
  constexpr std::array<std::uint64_t, 2> hashes{
      0x429266b020482dacULL, 0x4994cdbf9e59fb2aULL};
  auto commands = std::make_unique<render::CanvasCommands>();
  for (std::size_t index = 0; index < counts.size(); ++index) {
    const auto data = ui::ready_icon_path(static_cast<ui::ReadyIconPath>(index));
    assert(data.commands.size() == counts[index]);
    assert(data.fill_rule == render::FillRule::nonzero);
    commands->clear();
    const auto path = commands->create_path();
    render::append_vector_icon_path(*commands, path, data.commands);
    Reader reader{commands->command_bytes()};
    assert(reader.take<std::uint8_t>() == 61);
    assert(reader.take<std::uint32_t>() == path);
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    const auto digest = [&](std::uint8_t value) {
      hash = (hash ^ value) * 0x100000001b3ULL;
    };
    std::size_t decoded{};
    while (!reader.bytes.empty()) {
      const auto opcode = reader.take<std::uint8_t>();
      assert(reader.take<std::uint32_t>() == path);
      digest(opcode);
      std::size_t coordinates{};
      switch (opcode) {
        case 63:
        case 64:
          coordinates = 2;
          break;
        case 68:
          coordinates = 4;
          break;
        case 69:
          coordinates = 6;
          break;
        case 70:
          break;
        default:
          assert(false && "Unexpected Ready icon command");
      }
      for (std::size_t coordinate = 0; coordinate < coordinates; ++coordinate) {
        const auto bits = reader.take<std::uint32_t>();
        for (unsigned byte = 0; byte < 4; ++byte)
          digest(static_cast<std::uint8_t>(bits >> (byte * 8)));
      }
      ++decoded;
    }
    assert(decoded == counts[index]);
    assert(hash == hashes[index]);
  }
  assert(ui::ready_icon_path(static_cast<ui::ReadyIconPath>(255)).commands.empty());
}

}  // namespace

int main() { geometry(); }

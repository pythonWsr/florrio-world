#include "ui/home_icon_paths.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

using namespace florr::client;

namespace {

std::uint32_t word(std::span<const std::byte> bytes, std::size_t& at) {
  assert(at + 4 <= bytes.size());
  std::uint32_t value;
  std::memcpy(&value, bytes.data() + at, sizeof(value));
  at += sizeof(value);
  return value;
}

void normalized_emission() {
  static render::CanvasCommands commands;
  constexpr std::array<std::size_t, 10> counts{
      54, 37, 78, 18, 59, 26, 18, 13, 83, 21};
  constexpr std::array<std::uint64_t, 10> fingerprints{
      0x7538c5833a3b86c0ULL, 0x04ca5caaa42b9ba7ULL,
      0xf7a9935c8b64c8e7ULL, 0xe17cbca846a98601ULL,
      0xef5da601f1580c5bULL, 0x74ece6d14673d0e3ULL,
      0xc57eb8d5f487c0ceULL, 0x6277b2b304417c83ULL,
      0xb7f45d202240a63eULL, 0xc69f3404e1482ba4ULL};
  for (std::uint32_t index = 0; index < counts.size(); ++index) {
    commands.clear();
    const auto geometry =
        ui::home_icon_path(static_cast<ui::HomeIconResource>(index));
    assert(geometry.commands.size() == counts[index]);
    assert(geometry.fill_rule == render::FillRule::nonzero);
    const auto path = commands.create_path();
    render::append_vector_icon_path(commands, path, geometry.commands);
    const auto bytes = commands.command_bytes();
    std::size_t at = 0;
    assert(static_cast<std::uint8_t>(bytes[at++]) == 61);
    assert(word(bytes, at) == path);
    std::uint64_t fingerprint = 0xcbf29ce484222325ULL;
    const auto digest_byte = [&](std::uint8_t value) {
      fingerprint = (fingerprint ^ value) * 0x100000001b3ULL;
    };
    for (const auto& command : geometry.commands) {
      std::uint8_t opcode = 0;
      std::size_t coordinates = 0;
      switch (command.verb) {
        case render::VectorIconPathVerb::move:
          opcode = 63;
          coordinates = 2;
          break;
        case render::VectorIconPathVerb::line:
          opcode = 64;
          coordinates = 2;
          break;
        case render::VectorIconPathVerb::quadratic:
          opcode = 68;
          coordinates = 4;
          break;
        case render::VectorIconPathVerb::cubic:
          opcode = 69;
          coordinates = 6;
          break;
        case render::VectorIconPathVerb::close:
          opcode = 70;
          break;
      }
      assert(at < bytes.size());
      assert(static_cast<std::uint8_t>(bytes[at++]) == opcode);
      digest_byte(opcode);
      assert(word(bytes, at) == path);
      for (std::size_t coordinate = 0; coordinate < coordinates; ++coordinate) {
        const auto bits = word(bytes, at);
        assert(bits ==
               std::bit_cast<std::uint32_t>(command.coordinates[coordinate]));
        for (std::size_t byte = 0; byte < sizeof(bits); ++byte) {
          digest_byte(static_cast<std::uint8_t>(bits >> (byte * 8)));
        }
      }
    }
    assert(at == bytes.size());
    assert(fingerprint == fingerprints[index]);
    commands.release_path(path);
  }
  assert(ui::home_icon_path(static_cast<ui::HomeIconResource>(255))
             .commands.empty());
}

}  // namespace

int main() {
  normalized_emission();
}

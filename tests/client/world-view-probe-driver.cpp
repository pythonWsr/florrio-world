#include "net/world_view_decode.hpp"

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace florr::client::net;

std::vector<std::byte> unhex(std::string_view text) {
  if (text == "-") return {};
  assert(text.size() % 2 == 0);
  std::vector<std::byte> bytes;
  bytes.reserve(text.size() / 2);
  const auto digit = [](char value) -> unsigned {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    assert(false);
    return 0;
  };
  for (std::size_t index = 0; index < text.size(); index += 2) {
    bytes.push_back(static_cast<std::byte>((digit(text[index]) << 4) |
                                           digit(text[index + 1])));
  }
  return bytes;
}

void text(std::string_view value) {
  std::cout << '"';
  for (const auto character : value) {
    const auto byte = static_cast<unsigned char>(character);
    if (character == '"' || character == '\\') {
      std::cout << '\\' << character;
    } else if (byte < 32) {
      std::cout << "\\u00" << std::hex << std::setfill('0') << std::setw(2)
                << static_cast<unsigned>(byte) << std::dec;
    } else {
      std::cout << character;
    }
  }
  std::cout << '"';
}

void output(const WorldViewState& state, const PacketReader& reader,
            WorldViewDecodeResult result, std::size_t camera_updates) {
  std::cout << "{\"state\":{\"followHandle\":" << state.follow_handle;
  std::cout << ",\"deathSource\":{\"kind\":" << state.death_source.index();
  if (const auto* value = std::get_if<std::string>(&state.death_source)) {
    std::cout << ",\"text\":";
    text(*value);
  } else if (const auto* value =
                 std::get_if<WorldViewMobSource>(&state.death_source)) {
    std::cout << ",\"type\":" << static_cast<unsigned>(value->type)
              << ",\"rarity\":" << static_cast<unsigned>(value->rarity);
  } else {
    std::cout << ",\"code\":"
              << static_cast<unsigned>(
                     std::get<WorldViewSpecialSource>(state.death_source).code);
  }
  std::cout << "},\"squadInviter\":";
  if (state.squad_inviter) text(*state.squad_inviter);
  else std::cout << "null";
  std::cout << ",\"cameraXBits\":"
            << std::bit_cast<std::uint32_t>(state.camera_x)
            << ",\"referencedEntities\":[";
  for (std::size_t index = 0; index < state.referenced_entities.size(); ++index) {
    if (index) std::cout << ',';
    std::cout << state.referenced_entities[index];
  }
  std::cout << "],\"guildInvite\":";
  if (state.guild_invite) {
    std::cout << "{\"tag\":";
    text(state.guild_invite->tag);
    std::cout << ",\"name\":";
    text(state.guild_invite->name);
    std::cout << '}';
  } else {
    std::cout << "null";
  }
  std::cout << ",\"cameraYBits\":"
            << std::bit_cast<std::uint32_t>(state.camera_y)
            << ",\"zoomBits\":" << std::bit_cast<std::uint32_t>(state.zoom)
            << ",\"flags\":" << static_cast<unsigned>(state.flags)
            << "},\"cursor\":" << reader.cursor()
            << ",\"bitCursor\":" << reader.bit_cursor()
            << ",\"failed\":" << (reader.failed() ? "true" : "false")
            << ",\"status\":" << static_cast<unsigned>(result.status)
            << ",\"field\":" << result.field
            << ",\"cameraUpdates\":" << camera_updates << "}\n";
}

}  // namespace

int main() {
  std::string operation, baseline_hex, fields_hex;
  std::uint32_t field{}, bit_cursor{};
  while (std::cin >> operation >> field >> bit_cursor >> baseline_hex >>
         fields_hex) {
    const auto baseline = unhex(baseline_hex);
    const auto fields = unhex(fields_hex);
    WorldViewState state;
    if (!baseline.empty()) {
      PacketReader reader(baseline);
      assert(decode_view_full(reader, state).complete());
      assert(!reader.failed());
    }
    std::size_t camera_updates{};
    WorldViewObserver observer{
        .context = &camera_updates,
        .on_update = [](void* context, WorldViewField changed,
                        const WorldViewState&, WorldViewUpdateMode) noexcept {
          if (changed == WorldViewField::camera_x ||
              changed == WorldViewField::camera_y) {
            ++*static_cast<std::size_t*>(context);
          }
        }};
    PacketReader reader(fields, 0, bit_cursor);
    WorldViewDecodeResult result;
    if (operation == "full") {
      result = decode_view_full(reader, state, observer);
    } else if (operation == "sparse") {
      result = decode_view_sparse(reader, state, observer);
    } else {
      assert(operation == "field");
      result = decode_view_field(reader, state, field, observer);
    }
    output(state, reader, result, camera_updates);
  }
}

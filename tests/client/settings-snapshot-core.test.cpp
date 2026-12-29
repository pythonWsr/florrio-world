#include "net/settings_profile.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace net = florr::client::net;

std::vector<std::byte> unhex(std::string_view hex) {
  std::vector<std::byte> result;
  if (hex == "-") return result;
  assert(hex.size() % 2 == 0);
  for (std::size_t index = 0; index < hex.size(); index += 2) {
    unsigned value{};
    const auto parsed = std::from_chars(hex.data() + index, hex.data() + index + 2, value, 16);
    assert(parsed.ec == std::errc{});
    result.push_back(static_cast<std::byte>(value));
  }
  return result;
}

std::string hex(std::span<const std::byte> bytes) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::string result;
  for (const auto value : bytes) {
    const auto byte = std::to_integer<unsigned>(value);
    result += digits[byte >> 4];
    result += digits[byte & 15];
  }
  return result;
}

std::string projection(const net::SettingsProfile& profile) {
  std::vector<std::byte> bytes;
  const auto byte = [&](std::uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); };
  const auto word = [&](std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) byte(static_cast<std::uint8_t>(value >> shift));
  };
  for (const auto value : {
           profile.auto_activate_bonus, profile.equip_drops,
           profile.track_achievements_automatically, profile.auto_join_squads,
           profile.show_damage_numbers, profile.receive_squad_invites,
           profile.inventory_stack, profile.anonymize_scoreboard_names,
           profile.hide_other_petals, profile.fixed_joystick, profile.screen_shake,
           profile.local_chat, profile.whispers, profile.invert_attack,
           profile.invert_defend, profile.auto_save_loadout, profile.live_icons,
           profile.auto_search_petals, profile.movement_helper,
           profile.keyboard_movement, profile.touch_controls, profile.squad_chat,
           profile.guild_chat}) {
    byte(value ? 1 : 0);
  }
  for (const auto& loadout : profile.loadouts) {
    for (const auto petal : loadout.petals) {
      byte(petal.type);
      byte(petal.rarity);
    }
    word(std::bit_cast<std::uint32_t>(loadout.zoom));
  }
  byte(profile.tracked_achievement ? 1 : 0);
  word(profile.tracked_achievement.value_or(0));
  return hex(bytes);
}

std::string command(const net::SettingsProfile& profile) {
  std::array<std::byte, net::settings_profile_max_encoded_bytes + 3> storage{};
  net::PacketWriter writer(storage);
  assert(net::write_settings_profile_command(writer, profile));
  assert(!writer.failed());
  return hex(writer.bytes());
}

net::SettingsProfile decode(std::string_view value) {
  const auto bytes = unhex(value);
  net::PacketReader reader(bytes);
  return net::read_settings_profile(reader);
}

void observe_parse() {
  std::string input;
  std::uint32_t cursor{}, bit{};
  while (std::cin >> input >> cursor >> bit) {
    const auto bytes = unhex(input);
    net::PacketReader reader(bytes, cursor, bit);
    const auto profile = net::read_settings_profile(reader);
    std::cout << projection(profile) << ' ' << command(profile) << ' '
              << reader.cursor() << ' ' << reader.bit_cursor() << '\n';
  }
}

void observe_reconciliation() {
  std::string current_hex, received_hex;
  bool initialized{};
  while (std::cin >> current_hex >> received_hex >> initialized) {
    auto current = decode(current_hex);
    const auto received = decode(received_hex);
    std::size_t zoom_count{};
    std::cin >> zoom_count;
    for (std::size_t index = 0; index < zoom_count; ++index) {
      std::size_t row{};
      std::uint32_t bits{};
      std::cin >> row >> bits;
      current.loadouts.at(row).zoom = std::bit_cast<float>(bits);
    }
    bool edit_petals{};
    std::cin >> edit_petals;
    if (edit_petals) {
      unsigned type{}, rarity{};
      std::cin >> type >> rarity;
      for (auto& loadout : current.loadouts) {
        for (auto& petal : loadout.petals) {
          petal = {static_cast<std::uint8_t>(type), static_cast<std::uint8_t>(rarity)};
        }
      }
    }
    bool edit_achievement{};
    std::cin >> edit_achievement;
    if (edit_achievement) {
      std::uint32_t achievement{};
      std::cin >> achievement;
      current.tracked_achievement = achievement;
    }
    const auto result = net::reconcile_settings_profile(current, initialized, received);
    const char* name = result == net::SettingsProfileResolution::installed ? "installed"
        : result == net::SettingsProfileResolution::unchanged ? "unchanged" : "reply_current";
    std::cout << name << ' ' << initialized << ' ' << projection(current) << ' '
              << (result == net::SettingsProfileResolution::reply_current ? command(current) : "-")
              << '\n';
  }
}

void defaults_and_bounds() {
  net::SettingsProfile current;
  assert(current.auto_activate_bonus);
  assert(!current.tracked_achievement);
  for (const auto& loadout : current.loadouts) {
    assert(loadout.zoom == 1);
    for (const auto petal : loadout.petals) assert(!petal.type && !petal.rarity);
  }
  const std::array<std::byte, 0> empty{};
  net::PacketReader reader(empty);
  const auto received = net::read_settings_profile(reader);
  assert(!received.auto_activate_bonus);
  assert(received.loadouts[0].zoom == 1);
  assert(reader.failed());
  bool initialized = false;
  assert(net::reconcile_settings_profile(current, initialized, received) ==
         net::SettingsProfileResolution::installed);
  assert(initialized && current == received);
  assert(net::reconcile_settings_profile(current, initialized, received) ==
         net::SettingsProfileResolution::unchanged);

  for (auto& loadout : current.loadouts) {
    for (auto& petal : loadout.petals) petal = {255, 255};
  }
  current.tracked_achievement = 0xffffffff;
  std::array<std::byte, net::settings_profile_max_encoded_bytes> storage{};
  net::PacketWriter writer(storage);
  assert(net::write_settings_profile(writer, current));
  assert(writer.size() == net::settings_profile_max_encoded_bytes);
  net::PacketWriter too_short(std::span(storage).first(storage.size() - 1));
  assert(!net::write_settings_profile(too_short, current));
  assert(too_short.failed());

  current.loadouts[0].zoom = -0.0f;
  auto equal = current;
  equal.loadouts[0].zoom = 0.0f;
  assert(net::reconcile_settings_profile(current, initialized, equal) ==
         net::SettingsProfileResolution::unchanged);
  assert(std::bit_cast<std::uint32_t>(current.loadouts[0].zoom) == 0x80000000);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "parse") {
    observe_parse();
  } else if (argc == 2 && std::string_view(argv[1]) == "reconcile") {
    observe_reconciliation();
  } else {
    defaults_and_bounds();
  }
}

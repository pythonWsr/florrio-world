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
  std::vector<std::byte> bytes;
  if (hex == "-") return bytes;
  assert(hex.size() % 2 == 0);
  for (std::size_t index = 0; index < hex.size(); index += 2) {
    unsigned value{};
    const auto parsed = std::from_chars(hex.data() + index, hex.data() + index + 2, value, 16);
    assert(parsed.ec == std::errc{});
    bytes.push_back(static_cast<std::byte>(value));
  }
  return bytes;
}

std::string projection(const net::SettingsProfile& profile) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::string result;
  const auto byte = [&](std::uint8_t value) {
    result += digits[value >> 4];
    result += digits[value & 15];
  };
  const auto word = [&](std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) byte(value >> shift);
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
  return result;
}

void observe() {
  std::string current_hex, update_hex;
  bool initialized{};
  std::uint32_t cursor{}, bit{};
  while (std::cin >> current_hex >> update_hex >> initialized >> cursor >> bit) {
    const auto current_bytes = unhex(current_hex), update_bytes = unhex(update_hex);
    net::PacketReader current_reader(current_bytes);
    auto current = net::read_settings_profile(current_reader);
    net::PacketReader payload(update_bytes, cursor, bit);
    const auto update = net::apply_settings_profile_update(payload, current, initialized);
    std::cout << update.applied << ' ' << projection(current) << ' '
              << update.fields.to_ulong() << ' ' << update.loadouts.to_ulong() << '\n';
  }
}

void sparse_acknowledgments() {
  net::SettingsProfile current;
  const std::array<std::byte, 4> bytes{
      std::byte{6}, std::byte{1}, std::byte{0}, std::byte{1}};
  net::PacketReader rejected(bytes);
  const auto before = current;
  const auto inactive = net::apply_settings_profile_update(rejected, current, false);
  assert(!inactive.applied && inactive.fields.none() && inactive.loadouts.none());
  assert(current == before && rejected.cursor() == 0);

  net::PacketReader accepted(bytes);
  const auto update = net::apply_settings_profile_update(accepted, current, true);
  assert(update.applied && update.fields.count() == 1 && update.loadouts.none());
  assert(update.contains(net::SettingsProfileField::show_damage_numbers));
  assert(!update.contains(net::SettingsProfileField::screen_shake));
  assert(!update.contains(static_cast<net::SettingsProfileField>(0)));
  assert(!update.contains(static_cast<net::SettingsProfileField>(255)));
  assert(!current.show_damage_numbers && current.screen_shake);
  assert(accepted.cursor() == 4 && !accepted.failed());

  const std::array<std::byte, 1> truncated{std::byte{12}};
  net::PacketReader missing(truncated);
  const auto missing_update = net::apply_settings_profile_update(missing, current, true);
  assert(missing_update.contains(net::SettingsProfileField::screen_shake));
  assert(!current.screen_shake && missing.failed());
}

void unknown_tags_do_not_skip_values() {
  net::SettingsProfile current;
  const std::array<std::byte, 4> bytes{
      std::byte{27}, std::byte{1}, std::byte{0}, std::byte{1}};
  net::PacketReader reader(bytes);
  const auto result = net::apply_settings_profile_update(reader, current, true);
  assert(result.applied && result.fields.none());
  assert(reader.cursor() == 2 && reader.remaining() == 2);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
  } else {
    sparse_acknowledgments();
    unknown_tags_do_not_skip_values();
  }
}

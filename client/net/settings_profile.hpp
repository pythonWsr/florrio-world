#pragma once

#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace florr::client::net {

struct SettingsLoadout {
  std::array<TypeRarity, 20> petals{};
  float zoom{1};
  bool operator==(const SettingsLoadout& other) const noexcept;
};

struct SettingsProfile {
  bool auto_activate_bonus{true};
  std::array<SettingsLoadout, 20> loadouts{};
  bool equip_drops{true};
  std::optional<std::uint32_t> tracked_achievement;
  bool track_achievements_automatically{true};
  bool auto_join_squads{true};
  bool show_damage_numbers{true};
  bool receive_squad_invites{true};
  bool inventory_stack{};
  bool anonymize_scoreboard_names{};
  bool hide_other_petals{};
  bool fixed_joystick{};
  bool screen_shake{true};
  bool local_chat{true};
  bool whispers{true};
  bool invert_attack{};
  bool invert_defend{};
  bool auto_save_loadout{true};
  bool live_icons{};
  bool auto_search_petals{true};
  bool movement_helper{true};
  bool keyboard_movement{};
  bool touch_controls{};
  bool squad_chat{true};
  bool guild_chat{true};
  bool operator==(const SettingsProfile&) const = default;
};

// Includes all 25 ordered fields, allowing the complete uint8 descriptor domain.
inline constexpr std::size_t settings_profile_max_encoded_bytes = 1335;

SettingsProfile read_settings_profile(PacketReader& reader) noexcept;
bool write_settings_profile(PacketWriter& writer,
                            const SettingsProfile& profile) noexcept;
bool write_settings_profile_command(PacketWriter& writer,
                                    const SettingsProfile& profile) noexcept;

enum class SettingsProfileResolution { installed, unchanged, reply_current };

// Initialized conflicts retain local values and require a complete command 90
// reply. Initialization itself does not make the account profile ready.
SettingsProfileResolution reconcile_settings_profile(
    SettingsProfile& current, bool& initialized,
    const SettingsProfile& received) noexcept;

enum class SettingsProfileField : std::uint8_t {
  auto_activate_bonus = 1,
  loadouts,
  equip_drops,
  tracked_achievement,
  track_achievements_automatically,
  auto_join_squads,
  show_damage_numbers,
  receive_squad_invites,
  inventory_stack,
  anonymize_scoreboard_names,
  hide_other_petals,
  fixed_joystick,
  screen_shake,
  local_chat,
  whispers,
  invert_attack,
  invert_defend,
  auto_save_loadout,
  live_icons,
  auto_search_petals,
  movement_helper,
  keyboard_movement,
  touch_controls,
  squad_chat,
  guild_chat,
};

struct SettingsProfileUpdateResult {
  bool applied{};
  std::bitset<25> fields;
  std::bitset<20> loadouts;
  [[nodiscard]] bool contains(SettingsProfileField field) const noexcept;
};

// Reads only the bounded command-43 payload. Accepted fields replace current
// values and acknowledge their local modifications, even on truncated values.
// A not-yet-initialized owner rejects the update without reading its payload.
SettingsProfileUpdateResult apply_settings_profile_update(
    PacketReader& payload, SettingsProfile& current, bool initialized) noexcept;

}  // namespace florr::client::net

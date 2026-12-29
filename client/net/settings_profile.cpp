#include "net/settings_profile.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::net {

namespace {

std::span<const std::byte> read_field(PacketReader& reader) noexcept {
  const auto requested = reader.read_varuint32();
  const auto actual = std::min<std::size_t>(requested, reader.remaining());
  const auto bytes = reader.read_bytes(actual);
  if (actual < requested) (void)reader.read_byte();
  return bytes;
}

bool write_field(PacketWriter& writer,
                 std::span<const std::byte> bytes) noexcept {
  if (!writer.write_varuint32(static_cast<std::uint32_t>(bytes.size()))) {
    return false;
  }
  for (const auto byte : bytes) {
    if (!writer.write_byte(std::to_integer<std::uint8_t>(byte))) return false;
  }
  return true;
}

bool write_bool(PacketWriter& writer, bool value) noexcept {
  return writer.write_varuint32(1) && writer.write_byte(value ? 1 : 0);
}

void read_loadouts(PacketReader& reader,
                   std::array<SettingsLoadout, 20>& loadouts) noexcept {
  PacketReader payload(read_field(reader));
  for (auto& loadout : loadouts) {
    for (auto& petal : loadout.petals) petal = payload.read_petal_pair();
    loadout.zoom = payload.read_finite_float32();
  }
}

std::optional<std::uint32_t> read_tracked_achievement(
    PacketReader& reader) noexcept {
  PacketReader payload(read_field(reader));
  if (!payload.read_bit()) return std::nullopt;
  return payload.read_varuint32();
}

bool write_loadouts(PacketWriter& writer,
                    const std::array<SettingsLoadout, 20>& loadouts) noexcept {
  std::array<std::byte, 1280> bytes{};
  PacketWriter payload(bytes);
  for (const auto& loadout : loadouts) {
    for (const auto& petal : loadout.petals) {
      if (!payload.write_type_rarity(petal)) return false;
    }
    const auto zoom = std::bit_cast<std::uint32_t>(loadout.zoom);
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
      if (!payload.write_byte(static_cast<std::uint8_t>(zoom >> shift))) {
        return false;
      }
    }
  }
  return write_field(writer, payload.bytes());
}

bool write_tracked_achievement(
    PacketWriter& writer,
    const std::optional<std::uint32_t>& achievement) noexcept {
  std::array<std::byte, 6> bytes{};
  PacketWriter payload(bytes);
  if (!payload.write_byte(achievement ? 1 : 0)) return false;
  if (achievement && !payload.write_varuint32(*achievement)) return false;
  return write_field(writer, payload.bytes());
}

}  // namespace

bool SettingsLoadout::operator==(const SettingsLoadout& other) const noexcept {
  if (zoom != other.zoom) return false;
  for (std::size_t index = 0; index < petals.size(); ++index) {
    if (petals[index].type != other.petals[index].type ||
        petals[index].rarity != other.petals[index].rarity) {
      return false;
    }
  }
  return true;
}

SettingsProfile read_settings_profile(PacketReader& reader) noexcept {
  SettingsProfile profile;
  profile.auto_activate_bonus = reader.read_length_prefixed_bool();
  for (std::uint32_t field = 2; field <= 25 && reader.remaining(); ++field) {
    if (field == 2) {
      read_loadouts(reader, profile.loadouts);
      continue;
    }
    if (field == 4) {
      profile.tracked_achievement = read_tracked_achievement(reader);
      continue;
    }
    const bool value = reader.read_length_prefixed_bool();
    switch (field) {
      case 3: profile.equip_drops = value; break;
      case 5: profile.track_achievements_automatically = value; break;
      case 6: profile.auto_join_squads = value; break;
      case 7: profile.show_damage_numbers = value; break;
      case 8: profile.receive_squad_invites = value; break;
      case 9: profile.inventory_stack = value; break;
      case 10: profile.anonymize_scoreboard_names = value; break;
      case 11: profile.hide_other_petals = value; break;
      case 12: profile.fixed_joystick = value; break;
      case 13: profile.screen_shake = value; break;
      case 14: profile.local_chat = value; break;
      case 15: profile.whispers = value; break;
      case 16: profile.invert_attack = value; break;
      case 17: profile.invert_defend = value; break;
      case 18: profile.auto_save_loadout = value; break;
      case 19: profile.live_icons = value; break;
      case 20: profile.auto_search_petals = value; break;
      case 21: profile.movement_helper = value; break;
      case 22: profile.keyboard_movement = value; break;
      case 23: profile.touch_controls = value; break;
      case 24: profile.squad_chat = value; break;
      case 25: profile.guild_chat = value; break;
      default: break;
    }
  }
  return profile;
}

bool write_settings_profile(PacketWriter& writer,
                            const SettingsProfile& profile) noexcept {
  return write_bool(writer, profile.auto_activate_bonus) &&
         write_loadouts(writer, profile.loadouts) &&
         write_bool(writer, profile.equip_drops) &&
         write_tracked_achievement(writer, profile.tracked_achievement) &&
         write_bool(writer, profile.track_achievements_automatically) &&
         write_bool(writer, profile.auto_join_squads) &&
         write_bool(writer, profile.show_damage_numbers) &&
         write_bool(writer, profile.receive_squad_invites) &&
         write_bool(writer, profile.inventory_stack) &&
         write_bool(writer, profile.anonymize_scoreboard_names) &&
         write_bool(writer, profile.hide_other_petals) &&
         write_bool(writer, profile.fixed_joystick) &&
         write_bool(writer, profile.screen_shake) &&
         write_bool(writer, profile.local_chat) &&
         write_bool(writer, profile.whispers) &&
         write_bool(writer, profile.invert_attack) &&
         write_bool(writer, profile.invert_defend) &&
         write_bool(writer, profile.auto_save_loadout) &&
         write_bool(writer, profile.live_icons) &&
         write_bool(writer, profile.auto_search_petals) &&
         write_bool(writer, profile.movement_helper) &&
         write_bool(writer, profile.keyboard_movement) &&
         write_bool(writer, profile.touch_controls) &&
         write_bool(writer, profile.squad_chat) &&
         write_bool(writer, profile.guild_chat);
}

bool write_settings_profile_command(PacketWriter& writer,
                                    const SettingsProfile& profile) noexcept {
  std::array<std::byte, settings_profile_max_encoded_bytes> bytes{};
  PacketWriter payload(bytes);
  return write_settings_profile(payload, profile) && writer.write_varuint32(90) &&
         write_field(writer, payload.bytes());
}

SettingsProfileResolution reconcile_settings_profile(
    SettingsProfile& current, bool& initialized,
    const SettingsProfile& received) noexcept {
  if (initialized) {
    return current == received ? SettingsProfileResolution::unchanged
                               : SettingsProfileResolution::reply_current;
  }
  current = received;
  initialized = true;
  return SettingsProfileResolution::installed;
}

bool SettingsProfileUpdateResult::contains(
    SettingsProfileField field) const noexcept {
  const auto index = static_cast<std::size_t>(field);
  return index >= 1 && index <= fields.size() && fields[index - 1];
}

SettingsProfileUpdateResult apply_settings_profile_update(
    PacketReader& payload, SettingsProfile& current, bool initialized) noexcept {
  SettingsProfileUpdateResult result;
  if (!initialized) return result;
  result.applied = true;
  std::uint32_t field{};
  while (payload.remaining()) {
    const auto delta = payload.read_sparse_delta();
    if (!delta) break;
    field += delta;
    if (!field || field > result.fields.size()) continue;
    result.fields.set(field - 1);
    switch (static_cast<SettingsProfileField>(field)) {
      case SettingsProfileField::loadouts: {
        PacketReader entries(read_field(payload));
        std::uint32_t index{};
        while (entries.remaining()) {
          const auto step = entries.read_sparse_delta();
          if (!step) break;
          index += step;
          if (!index || index > current.loadouts.size()) continue;
          auto& loadout = current.loadouts[index - 1];
          for (auto& petal : loadout.petals) petal = entries.read_petal_pair();
          loadout.zoom = entries.read_finite_float32();
          result.loadouts.set(index - 1);
        }
        break;
      }
      case SettingsProfileField::tracked_achievement:
        current.tracked_achievement = read_tracked_achievement(payload);
        break;
      case SettingsProfileField::auto_activate_bonus:
        current.auto_activate_bonus = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::equip_drops:
        current.equip_drops = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::track_achievements_automatically:
        current.track_achievements_automatically = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::auto_join_squads:
        current.auto_join_squads = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::show_damage_numbers:
        current.show_damage_numbers = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::receive_squad_invites:
        current.receive_squad_invites = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::inventory_stack:
        current.inventory_stack = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::anonymize_scoreboard_names:
        current.anonymize_scoreboard_names = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::hide_other_petals:
        current.hide_other_petals = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::fixed_joystick:
        current.fixed_joystick = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::screen_shake:
        current.screen_shake = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::local_chat:
        current.local_chat = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::whispers:
        current.whispers = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::invert_attack:
        current.invert_attack = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::invert_defend:
        current.invert_defend = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::auto_save_loadout:
        current.auto_save_loadout = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::live_icons:
        current.live_icons = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::auto_search_petals:
        current.auto_search_petals = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::movement_helper:
        current.movement_helper = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::keyboard_movement:
        current.keyboard_movement = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::touch_controls:
        current.touch_controls = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::squad_chat:
        current.squad_chat = payload.read_length_prefixed_bool(); break;
      case SettingsProfileField::guild_chat:
        current.guild_chat = payload.read_length_prefixed_bool(); break;
    }
  }
  return result;
}

}  // namespace florr::client::net

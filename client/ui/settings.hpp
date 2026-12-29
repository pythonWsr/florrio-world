#pragma once

#include "net/settings_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace florr::client::ui {

enum class SettingField : std::uint8_t {
  equip_drops = 3,
  auto_join_squads = 6,
  show_damage_numbers = 7,
  receive_squad_invites = 8,
  hide_other_petals = 11,
  fixed_joystick = 12,
  screen_shake = 13,
  invert_attack = 16,
  invert_defend = 17,
  auto_save_loadout = 18,
  live_icons = 19,
  auto_search_petals = 20,
  movement_helper = 21,
  keyboard_movement = 22,
  touch_controls = 23,
};

enum class SettingsTab : std::uint8_t { game, graphics, controls, credits };

struct SettingsCheckboxDescriptor {
  SettingField field;
  SettingsTab tab;
  std::string_view translation_key;
};

std::span<const SettingsCheckboxDescriptor> settings_checkboxes() noexcept;

struct SettingsCommand {
  std::uint32_t sequence{};
  std::uint8_t length{};
  std::array<std::uint8_t, 64> bytes{};
  std::uint8_t envelope_begin{};

  // The reliable transport owns the request sequence, not this borrowed view.
  std::span<const std::byte> envelope() const noexcept;
};

struct SettingsCommandSink {
  void* context{};
  // A successful sink must copy the envelope before returning.
  bool (*enqueue)(void*, std::span<const std::byte>) noexcept{};
};

struct SettingToggle {
  bool enabled{};
  bool modified{};
};

struct SettingsModel {
  net::SettingsProfile profile{};
  SettingToggle equip_drops{true};
  SettingToggle auto_join_squads{true};
  SettingToggle show_damage_numbers{true};
  SettingToggle receive_squad_invites{true};
  SettingToggle hide_other_petals{};
  SettingToggle fixed_joystick{};
  SettingToggle screen_shake{true};
  SettingToggle invert_attack{};
  SettingToggle invert_defend{};
  SettingToggle auto_save_loadout{true};
  SettingToggle live_icons{};
  SettingToggle auto_search_petals{true};
  SettingToggle movement_helper{true};
  SettingToggle keyboard_movement{};
  SettingToggle touch_controls{};
  SettingsTab tab{};
  std::array<SettingsCommand, 16> queue{};
  std::uint8_t queue_head{};
  std::uint8_t queue_size{};
  std::uint32_t page{};
  std::uint8_t account_data{};
  std::uint8_t profile_ready{};
  std::uint8_t initialized{};
  std::uint8_t dirty{};
  float alpha{};
  std::uint32_t next_sequence{3};
};

void reset(SettingsModel& model) noexcept;
void install(SettingsModel& model, const net::SettingsProfile& profile) noexcept;
net::SettingsProfile settings_snapshot(const SettingsModel& model) noexcept;
void acknowledge_settings_update(
    SettingsModel& model, const net::SettingsProfile& current,
    const net::SettingsProfileUpdateResult& update) noexcept;
net::SettingsProfileResolution receive_settings_snapshot(
    SettingsModel& model, const net::SettingsProfile& received) noexcept;
net::SettingsProfileUpdateResult receive_settings_update(
    SettingsModel& model, net::PacketReader& reader) noexcept;
void set_readiness(SettingsModel& model, bool account_data, bool profile_ready,
                   bool initialized) noexcept;
void set_sequence(SettingsModel& model, std::uint32_t sequence) noexcept;
void set_page(SettingsModel& model, std::uint32_t page) noexcept;
void advance(SettingsModel& model, float elapsed_ms) noexcept;
float advance_alpha(float alpha, float elapsed_ms, bool open) noexcept;
bool interactive(const SettingsModel& model) noexcept;
bool set_field(SettingsModel& model, std::uint8_t field, bool value) noexcept;
void flush(SettingsModel& model) noexcept;
std::uint8_t value(const SettingsModel& model, std::uint32_t field) noexcept;
std::uint32_t queue_count(const SettingsModel& model) noexcept;
const SettingsCommand* queue_peek(const SettingsModel& model, std::uint32_t index) noexcept;
void queue_pop(SettingsModel& model) noexcept;
std::uint32_t handoff_settings_commands(
    SettingsModel& model, const SettingsCommandSink& sink) noexcept;

}  // namespace florr::client::ui

#pragma once

#include <array>
#include <cstdint>

namespace florr::client::ui {

enum class SettingField : std::uint8_t {
  equip_drops = 3,
  receive_squad_invites = 8,
  hide_other_petals = 11,
};

struct SettingsCommand {
  std::uint32_t sequence{};
  std::uint8_t length{};
  std::array<std::uint8_t, 32> bytes{};
};

struct SettingToggle {
  bool enabled{};
  bool modified{};
};

struct SettingsModel {
  SettingToggle equip_drops{};
  SettingToggle receive_squad_invites{};
  SettingToggle hide_other_petals{};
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

}  // namespace florr::client::ui

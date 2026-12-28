#pragma once

#include "ui/settings.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::input {

struct SettingsPointer {
  float x{};
  float y{};
  bool down{};
  std::optional<ui::SettingField> pressed_field{};
};

void reset(SettingsPointer& pointer) noexcept;
std::int32_t move(SettingsPointer& pointer, float x, float y) noexcept;
std::int32_t press(SettingsPointer& pointer, const ui::SettingsModel& settings,
                   float x, float y) noexcept;
std::int32_t release(SettingsPointer& pointer, ui::SettingsModel& settings,
                     float x, float y) noexcept;
std::int32_t hit(const ui::SettingsModel& settings, float x, float y) noexcept;

}  // namespace florr::client::input

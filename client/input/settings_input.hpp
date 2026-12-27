#pragma once

#include "ui/settings.hpp"

#include <cstdint>

namespace florr::client::input {

struct SettingsPointer {
  float x{};
  float y{};
  std::uint8_t down{};
  std::uint8_t pressed_field{0xff};
};

void reset(SettingsPointer& pointer) noexcept;
std::int32_t move(SettingsPointer& pointer, float x, float y) noexcept;
std::int32_t press(SettingsPointer& pointer, const ui::SettingsModel& settings,
                   float x, float y) noexcept;
std::int32_t release(SettingsPointer& pointer, ui::SettingsModel& settings,
                     float x, float y) noexcept;
std::int32_t hit(const ui::SettingsModel& settings, float x, float y) noexcept;

}  // namespace florr::client::input

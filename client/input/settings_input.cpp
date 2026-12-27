#include "input/settings_input.hpp"

#include "input/rectangle.hpp"

namespace florr::client::input {

namespace {

struct Row {
  std::uint8_t field;
  float x;
  float y;
};

constexpr Row rows[] = {
  {static_cast<std::uint8_t>(ui::SettingField::receive_squad_invites), 45.0f, 247.0f},
  {static_cast<std::uint8_t>(ui::SettingField::hide_other_petals), 45.0f, 279.0f},
  {static_cast<std::uint8_t>(ui::SettingField::equip_drops), 45.0f, 310.0f},
};

bool inside(const Row& row, float x, float y) noexcept {
  return contains(rectangle({1, 0, 0, 1, row.x, row.y}, -12.5f, -12.5f, 25, 25), {x, y});
}

}  // namespace

void reset(SettingsPointer& pointer) noexcept { pointer = {}; pointer.pressed_field = 0xff; }

std::int32_t hit(const ui::SettingsModel& settings, float x, float y) noexcept {
  if (!ui::interactive(settings)) return -1;
  for (const auto& row : rows) if (inside(row, x, y)) return row.field;
  return -1;
}

std::int32_t move(SettingsPointer& pointer, float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  if (!pointer.down) return -1;
  return pointer.pressed_field;
}

std::int32_t press(SettingsPointer& pointer, const ui::SettingsModel& settings,
                   float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  pointer.down = 1;
  pointer.pressed_field = static_cast<std::uint8_t>(hit(settings, x, y));
  return pointer.pressed_field == 0xff ? -1 : pointer.pressed_field;
}

std::int32_t release(SettingsPointer& pointer, ui::SettingsModel& settings,
                     float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  const auto field = pointer.pressed_field;
  pointer.down = 0;
  pointer.pressed_field = 0xff;
  if (field == 0xff || hit(settings, x, y) != field) return -1;
  const auto next = ui::value(settings, field) == 0;
  return ui::set_field(settings, field, next) ? field : -1;
}

}  // namespace florr::client::input

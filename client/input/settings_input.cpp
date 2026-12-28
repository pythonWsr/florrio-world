#include "input/settings_input.hpp"

#include "input/rectangle.hpp"

namespace florr::client::input {

namespace {

struct Row {
  ui::SettingField field;
  float x;
  float y;
};

constexpr Row rows[] = {
  {ui::SettingField::receive_squad_invites, 45.0f, 247.0f},
  {ui::SettingField::hide_other_petals, 45.0f, 279.0f},
  {ui::SettingField::equip_drops, 45.0f, 310.0f},
};

bool inside(const Row& row, float x, float y) noexcept {
  return contains(rectangle({1, 0, 0, 1, row.x, row.y}, -12.5f, -12.5f, 25, 25), {x, y});
}

}  // namespace

void reset(SettingsPointer& pointer) noexcept { pointer = {}; }

std::int32_t hit(const ui::SettingsModel& settings, float x, float y) noexcept {
  if (!ui::interactive(settings)) return -1;
  for (const auto& row : rows) {
    if (inside(row, x, y)) return static_cast<std::int32_t>(row.field);
  }
  return -1;
}

std::int32_t move(SettingsPointer& pointer, float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  if (!pointer.down) return -1;
  return pointer.pressed_field
             ? static_cast<std::int32_t>(*pointer.pressed_field)
             : 0xff;
}

std::int32_t press(SettingsPointer& pointer, const ui::SettingsModel& settings,
                   float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  pointer.down = true;
  const auto field = hit(settings, x, y);
  pointer.pressed_field = field < 0
                              ? std::nullopt
                              : std::optional(static_cast<ui::SettingField>(field));
  return field;
}

std::int32_t release(SettingsPointer& pointer, ui::SettingsModel& settings,
                     float x, float y) noexcept {
  pointer.x = x;
  pointer.y = y;
  const auto field = pointer.pressed_field;
  pointer.down = false;
  pointer.pressed_field.reset();
  if (!field || hit(settings, x, y) != static_cast<std::int32_t>(*field)) return -1;
  const auto id = static_cast<std::uint8_t>(*field);
  const auto next = ui::value(settings, id) == 0;
  return ui::set_field(settings, id, next) ? id : -1;
}

}  // namespace florr::client::input

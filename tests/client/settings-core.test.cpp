#include "input/settings_input.hpp"
#include "ui/settings.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

namespace {

namespace ui = florr::client::ui;
namespace input = florr::client::input;

constexpr std::uint8_t equip =
    static_cast<std::uint8_t>(ui::SettingField::equip_drops);
constexpr std::uint8_t invites =
    static_cast<std::uint8_t>(ui::SettingField::receive_squad_invites);
constexpr std::uint8_t hide =
    static_cast<std::uint8_t>(ui::SettingField::hide_other_petals);

ui::SettingsModel ready() {
  ui::SettingsModel model;
  ui::reset(model);
  ui::set_readiness(model, true, true, true);
  ui::set_page(model, 1);
  ui::advance(model, 1000.0f);
  assert(ui::interactive(model));
  return model;
}

template <std::size_t Size>
void expect(const ui::SettingsCommand& command,
            const std::array<std::uint8_t, Size>& expected) {
  assert(command.length == Size);
  assert(std::equal(expected.begin(), expected.end(), command.bytes.begin()));
}

void defaults_and_gates() {
  ui::SettingsModel model;
  ui::reset(model);
  assert(ui::value(model, equip) == 1);
  assert(ui::value(model, invites) == 1);
  assert(ui::value(model, hide) == 0);
  assert(ui::value(model, 0) == 0xff);
  assert(ui::value(model, 259) == 0xff);
  assert(!ui::set_field(model, equip, false));
  assert(!model.equip_drops.modified);
  assert(!model.dirty);
  ui::set_page(model, 1);
  ui::advance(model, 1000.0f);
  assert(!ui::set_field(model, equip, false));
  ui::set_readiness(model, false, false, true);
  assert(ui::set_field(model, equip, false));
  assert(model.equip_drops.modified);
  assert(model.dirty);
  for (const auto readiness : {std::array{false, false, false},
                               std::array{true, false, true},
                               std::array{false, true, true}}) {
    ui::set_readiness(model, readiness[0], readiness[1], readiness[2]);
    ui::flush(model);
    assert(ui::queue_count(model) == 0);
    assert(model.equip_drops.modified);
    assert(model.dirty);
  }
  ui::set_readiness(model, true, true, true);
  ui::flush(model);
  assert(ui::queue_count(model) == 1);
  assert(!model.equip_drops.modified);
  assert(!model.dirty);
  const auto* command = ui::queue_peek(model, 0);
  assert(command);
  assert(command->sequence == 3);
  expect(*command, std::array<std::uint8_t, 7>{3, 0x2b, 4, 2, 1, 0, 1});
  ui::flush(model);
  assert(ui::queue_count(model) == 1);
}

void batch_and_reset() {
  auto model = ready();
  assert(!ui::set_field(model, equip, true));
  assert(!ui::set_field(model, 4, false));
  assert(ui::set_field(model, hide, true));
  assert(ui::set_field(model, invites, false));
  assert(ui::set_field(model, equip, false));
  ui::flush(model);
  expect(*ui::queue_peek(model, 0),
         std::array<std::uint8_t, 13>{
             3, 0x2b, 10, 2, 1, 0, 4, 1, 0, 2, 1, 1, 1});
  assert(!model.equip_drops.modified);
  assert(!model.receive_squad_invites.modified);
  assert(!model.hide_other_petals.modified);
  assert(ui::set_field(model, invites, true));
  assert(ui::set_field(model, invites, false));
  ui::flush(model);
  expect(*ui::queue_peek(model, 1),
         std::array<std::uint8_t, 7>{4, 0x2b, 4, 9, 1, 0, 1});
  ui::reset(model);
  assert(ui::queue_count(model) == 0);
  assert(!ui::queue_peek(model, 0));
  assert(model.next_sequence == 3);
  assert(model.equip_drops.enabled && model.receive_squad_invites.enabled);
  assert(!model.hide_other_petals.enabled);
  assert(!model.dirty);
  assert(model.page == 0 && model.alpha == 0);
}

void sequence_and_queue() {
  auto model = ready();
  ui::set_sequence(model, UINT32_MAX);
  assert(ui::set_field(model, hide, true));
  ui::flush(model);
  const auto* first = ui::queue_peek(model, 0);
  assert(first && first->sequence == UINT32_MAX);
  expect(*first, std::array<std::uint8_t, 11>{
                     255, 255, 255, 255, 15, 0x2b, 4, 10, 1, 1, 1});
  assert(model.next_sequence == 0);
  ui::queue_pop(model);
  ui::queue_pop(model);
  assert(!ui::queue_count(model));
  for (std::uint32_t sequence = 0; sequence < 64; ++sequence) {
    assert(ui::set_field(model, hide, sequence % 2 != 0));
    ui::flush(model);
    const auto* command = ui::queue_peek(model, 0);
    assert(command && command->sequence == sequence);
    assert(command->bytes[0] == sequence);
    assert(!ui::queue_peek(model, 1));
    ui::queue_pop(model);
  }
  for (std::uint32_t index = 0; index < model.queue.size(); ++index) {
    assert(ui::set_field(model, hide, index % 2 != 0));
    ui::flush(model);
    assert(ui::queue_count(model) == index + 1);
  }
  for (std::uint32_t index = 0; index < model.queue.size(); ++index) {
    assert(ui::queue_peek(model, index)->sequence == index + 64);
  }
}

void pointer_state() {
  auto model = ready();
  input::SettingsPointer pointer;
  assert(input::move(pointer, 45, 247) == -1);
  assert(input::press(pointer, model, 45, 247) == invites);
  assert(pointer.down && pointer.pressed_field == ui::SettingField::receive_squad_invites);
  assert(input::move(pointer, 1000, 1000) == invites);
  assert(input::release(pointer, model, 1000, 1000) == -1);
  assert(ui::value(model, invites) == 1);
  assert(!pointer.down && !pointer.pressed_field);
  assert(input::release(pointer, model, 45, 247) == -1);
  assert(input::press(pointer, model, 45, 279) == hide);
  assert(input::release(pointer, model, 45, 310) == -1);
  assert(input::press(pointer, model, 45, 310) == equip);
  assert(input::release(pointer, model, 45, 310) == equip);
  assert(ui::value(model, equip) == 0);
  assert(input::press(pointer, model, 1000, 1000) == -1);
  assert(input::move(pointer, 45, 247) == 0xff);
  assert(input::release(pointer, model, 45, 247) == -1);
  assert(input::press(pointer, model, 45, 247) == invites);
  input::reset(pointer);
  assert(!pointer.down && !pointer.pressed_field);
  assert(input::release(pointer, model, 45, 247) == -1);
  assert(input::hit(model, 32.5f, 247) == invites);
  assert(input::hit(model, 57.5f, 247) == invites);
  assert(input::hit(model, 32.49f, 247) == -1);
  assert(input::hit(model, std::numeric_limits<float>::quiet_NaN(), 247) == -1);
  ui::set_page(model, 0);
  assert(input::hit(model, 45, 247) == -1);
}

void alpha_state() {
  const auto alpha = ui::advance_alpha(0.0f, 1000, true);
  assert(alpha > 0.999f && alpha <= 1.0f);
  assert(ui::advance_alpha(0.25f, 0, true) == 0.25f);
  assert(ui::advance_alpha(0.25f, -10, true) == 0.25f);
  assert(ui::advance_alpha(1, 1000, false) < 0.001f);
  auto model = ready();
  model.alpha = 0.89f;
  assert(!ui::interactive(model));
  model.alpha = 0.91f;
  assert(ui::interactive(model));
}

void full_queue() {
  auto model = ready();
  for (std::uint32_t index = 0; index <= model.queue.size(); ++index) {
    ui::set_field(model, hide, index % 2 == 0);
    ui::flush(model);
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1 && std::string_view(argv[1]) == "full-queue") {
    full_queue();
    return 1;
  }
  defaults_and_gates();
  batch_and_reset();
  sequence_and_queue();
  pointer_state();
  alpha_state();
}

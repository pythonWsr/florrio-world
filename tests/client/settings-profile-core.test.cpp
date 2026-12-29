#include "net/settings_profile.hpp"
#include "ui/settings.hpp"

#include <array>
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
namespace ui = florr::client::ui;

constexpr std::array fields{
    ui::SettingField::equip_drops, ui::SettingField::auto_join_squads,
    ui::SettingField::show_damage_numbers, ui::SettingField::receive_squad_invites,
    ui::SettingField::hide_other_petals, ui::SettingField::fixed_joystick,
    ui::SettingField::screen_shake, ui::SettingField::invert_attack,
    ui::SettingField::invert_defend, ui::SettingField::auto_save_loadout,
    ui::SettingField::live_icons, ui::SettingField::auto_search_petals,
    ui::SettingField::movement_helper, ui::SettingField::keyboard_movement,
    ui::SettingField::touch_controls};

std::string values(const ui::SettingsModel& model) {
  std::string result;
  for (const auto field : fields) {
    result += ui::value(model, static_cast<std::uint32_t>(field)) ? '1' : '0';
  }
  return result;
}

void defaults_and_partial_snapshots() {
  const std::array<std::uint8_t, 0> empty{};
  net::PacketReader empty_reader(std::as_bytes(std::span(empty)));
  ui::SettingsModel model;
  ui::install(model, net::read_settings_profile(empty_reader));
  assert(values(model) == "111100100101100");
  assert(model.initialized);
  assert(!model.dirty);
  assert(empty_reader.failed());

  const std::array<std::uint8_t, 4> equip_only{0, 0, 1, 0};
  net::PacketReader equip_reader(std::as_bytes(std::span(equip_only)));
  ui::install(model, net::read_settings_profile(equip_reader));
  assert(values(model) == "011100100101100");
  assert(equip_reader.cursor() == equip_only.size());
  assert(!equip_reader.failed());
}

void full_snapshot_and_command_order() {
  std::vector<std::uint8_t> bytes;
  for (std::uint32_t field = 1; field <= 25; ++field) {
    if (field == 2 || field == 4) {
      bytes.push_back(0);
    } else {
      bytes.push_back(1);
      bytes.push_back(0xff);
    }
  }
  net::PacketReader reader(std::as_bytes(std::span(bytes)));
  ui::SettingsModel model;
  ui::set_readiness(model, true, true, false);
  ui::set_page(model, 1);
  model.alpha = 1;
  ui::install(model, net::read_settings_profile(reader));
  assert(values(model) == std::string(fields.size(), '1'));
  assert(reader.cursor() == bytes.size());
  assert(!reader.failed());
  assert(ui::settings_checkboxes().size() == fields.size());
  assert(ui::settings_checkboxes().front().field ==
         ui::SettingField::auto_join_squads);

  for (const auto field : fields) {
    assert(ui::set_field(model, static_cast<std::uint8_t>(field), false));
  }
  ui::flush(model);
  const auto* command = ui::queue_peek(model, 0);
  assert(command);
  assert(command->length == 49);
  assert(command->bytes[0] == 3);
  assert(command->bytes[1] == 43);
  assert(command->bytes[2] == 46);
  std::uint8_t previous{};
  for (std::size_t index = 0; index < fields.size(); ++index) {
    const auto field = static_cast<std::uint8_t>(fields[index]);
    assert(command->bytes[3 + index * 3] == ((field - previous) ^ 1));
    assert(command->bytes[4 + index * 3] == 1);
    assert(command->bytes[5 + index * 3] == 0);
    previous = field;
  }
  assert(command->bytes[48] == 1);
  assert(!model.dirty);
}

void observe() {
  std::string hex;
  std::uint32_t cursor{}, bit{};
  while (std::cin >> hex >> cursor >> bit) {
    std::vector<std::uint8_t> bytes;
    if (hex != "-") {
      assert(hex.size() % 2 == 0);
      for (std::size_t at = 0; at < hex.size(); at += 2) {
        unsigned value{};
        const auto result =
            std::from_chars(hex.data() + at, hex.data() + at + 2, value, 16);
        assert(result.ec == std::errc{});
        bytes.push_back(static_cast<std::uint8_t>(value));
      }
    }
    net::PacketReader reader(std::as_bytes(std::span(bytes)), cursor, bit);
    ui::SettingsModel model;
    ui::install(model, net::read_settings_profile(reader));
    std::cout << values(model) << ' ' << reader.cursor() << ' '
              << reader.bit_cursor() << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
    return 0;
  }
  defaults_and_partial_snapshots();
  full_snapshot_and_command_order();
}

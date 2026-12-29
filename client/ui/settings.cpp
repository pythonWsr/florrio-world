#include "ui/settings.hpp"

#include "net/packet_writer.hpp"

#include <algorithm>
#include <cmath>
#include <span>

namespace florr::client::ui {

namespace {

struct SettingBinding {
  SettingField field;
  SettingToggle SettingsModel::*toggle;
  bool net::SettingsProfile::*profile;
};

constexpr std::array setting_bindings{
    SettingBinding{SettingField::equip_drops, &SettingsModel::equip_drops,
                   &net::SettingsProfile::equip_drops},
    SettingBinding{SettingField::auto_join_squads, &SettingsModel::auto_join_squads,
                   &net::SettingsProfile::auto_join_squads},
    SettingBinding{SettingField::show_damage_numbers, &SettingsModel::show_damage_numbers,
                   &net::SettingsProfile::show_damage_numbers},
    SettingBinding{SettingField::receive_squad_invites, &SettingsModel::receive_squad_invites,
                   &net::SettingsProfile::receive_squad_invites},
    SettingBinding{SettingField::hide_other_petals, &SettingsModel::hide_other_petals,
                   &net::SettingsProfile::hide_other_petals},
    SettingBinding{SettingField::fixed_joystick, &SettingsModel::fixed_joystick,
                   &net::SettingsProfile::fixed_joystick},
    SettingBinding{SettingField::screen_shake, &SettingsModel::screen_shake,
                   &net::SettingsProfile::screen_shake},
    SettingBinding{SettingField::invert_attack, &SettingsModel::invert_attack,
                   &net::SettingsProfile::invert_attack},
    SettingBinding{SettingField::invert_defend, &SettingsModel::invert_defend,
                   &net::SettingsProfile::invert_defend},
    SettingBinding{SettingField::auto_save_loadout, &SettingsModel::auto_save_loadout,
                   &net::SettingsProfile::auto_save_loadout},
    SettingBinding{SettingField::live_icons, &SettingsModel::live_icons,
                   &net::SettingsProfile::live_icons},
    SettingBinding{SettingField::auto_search_petals, &SettingsModel::auto_search_petals,
                   &net::SettingsProfile::auto_search_petals},
    SettingBinding{SettingField::movement_helper, &SettingsModel::movement_helper,
                   &net::SettingsProfile::movement_helper},
    SettingBinding{SettingField::keyboard_movement, &SettingsModel::keyboard_movement,
                   &net::SettingsProfile::keyboard_movement},
    SettingBinding{SettingField::touch_controls, &SettingsModel::touch_controls,
                   &net::SettingsProfile::touch_controls}};

constexpr std::array checkbox_descriptors{
    SettingsCheckboxDescriptor{SettingField::auto_join_squads, SettingsTab::game,
                               "UI/Settings/AutoJoinSquads"},
    SettingsCheckboxDescriptor{SettingField::receive_squad_invites, SettingsTab::game,
                               "UI/Settings/ReceiveSquadInvites"},
    SettingsCheckboxDescriptor{SettingField::hide_other_petals, SettingsTab::game,
                               "UI/Settings/HideOtherPetals"},
    SettingsCheckboxDescriptor{SettingField::equip_drops, SettingsTab::game,
                               "UI/Settings/EquipDrops"},
    SettingsCheckboxDescriptor{SettingField::show_damage_numbers, SettingsTab::graphics,
                               "UI/Settings/ShowDamageNumbers"},
    SettingsCheckboxDescriptor{SettingField::screen_shake, SettingsTab::graphics,
                               "UI/Settings/ScreenShake"},
    SettingsCheckboxDescriptor{SettingField::live_icons, SettingsTab::graphics,
                               "UI/Settings/LiveIcons"},
    SettingsCheckboxDescriptor{SettingField::touch_controls, SettingsTab::controls,
                               "UI/Settings/TouchControls"},
    SettingsCheckboxDescriptor{SettingField::keyboard_movement, SettingsTab::controls,
                               "UI/Settings/KeyboardMovement"},
    SettingsCheckboxDescriptor{SettingField::movement_helper, SettingsTab::controls,
                               "UI/Settings/MovementHelper"},
    SettingsCheckboxDescriptor{SettingField::auto_search_petals, SettingsTab::controls,
                               "UI/Settings/AutoSearchPetals"},
    SettingsCheckboxDescriptor{SettingField::fixed_joystick, SettingsTab::controls,
                               "UI/Settings/FixedJoystick"},
    SettingsCheckboxDescriptor{SettingField::invert_attack, SettingsTab::controls,
                               "UI/Settings/InvertAttack"},
    SettingsCheckboxDescriptor{SettingField::invert_defend, SettingsTab::controls,
                               "UI/Settings/InvertDefend"},
    SettingsCheckboxDescriptor{SettingField::auto_save_loadout, SettingsTab::controls,
                               "UI/Settings/AutoSaveLoadout"}};

template <class Model>
auto state_for(Model& model, std::uint32_t field) noexcept
    -> decltype(&model.equip_drops) {
  for (const auto& binding : setting_bindings)
    if (static_cast<std::uint8_t>(binding.field) == field)
      return &(model.*binding.toggle);
  return nullptr;
}

void enqueue(SettingsModel& model) noexcept {
  if (model.queue_size >= model.queue.size()) __builtin_trap();
  auto& command = model.queue[(model.queue_head + model.queue_size) % model.queue.size()];
  command = {};
  command.sequence = model.next_sequence++;
  net::PacketWriter writer(std::as_writable_bytes(std::span(command.bytes)));
  if (!writer.write_varuint32(command.sequence)) __builtin_trap();
  command.envelope_begin = static_cast<std::uint8_t>(writer.size());
  if (!writer.write_byte(0x2b)) __builtin_trap();
  std::uint8_t payload_length = 1;
  for (const auto& binding : setting_bindings) {
    if ((model.*binding.toggle).modified) {
      payload_length += 3;
    }
  }
  if (!writer.write_byte(payload_length)) __builtin_trap();
  std::uint8_t previous = 0;
  for (const auto& binding : setting_bindings) {
    auto& state = model.*binding.toggle;
    if (!state.modified) continue;
    const auto id = static_cast<std::uint8_t>(binding.field);
    if (!writer.write_byte(static_cast<std::uint8_t>((id - previous) ^ 1)) ||
        !writer.write_byte(1) ||
        !writer.write_byte(static_cast<std::uint8_t>(state.enabled))) {
      __builtin_trap();
    }
    state.modified = false;
    previous = id;
  }
  if (!writer.write_byte(1)) __builtin_trap();
  command.length = static_cast<std::uint8_t>(writer.size());
  ++model.queue_size;
}

}  // namespace

std::span<const std::byte> SettingsCommand::envelope() const noexcept {
  if (envelope_begin > length || length > bytes.size()) return {};
  return std::as_bytes(std::span(bytes)).first(length).subspan(envelope_begin);
}

std::span<const SettingsCheckboxDescriptor> settings_checkboxes() noexcept {
  return checkbox_descriptors;
}

void reset(SettingsModel& model) noexcept {
  model = {};
  model.next_sequence = 3;
}

void install(SettingsModel& model, const net::SettingsProfile& profile) noexcept {
  model.profile = profile;
  for (const auto& binding : setting_bindings)
    model.*binding.toggle = {profile.*binding.profile};
  model.dirty = 0;
  model.initialized = 1;
}

net::SettingsProfile settings_snapshot(const SettingsModel& model) noexcept {
  auto result = model.profile;
  for (const auto& binding : setting_bindings)
    result.*binding.profile = (model.*binding.toggle).enabled;
  return result;
}

void acknowledge_settings_update(
    SettingsModel& model, const net::SettingsProfile& current,
    const net::SettingsProfileUpdateResult& update) noexcept {
  if (!update.applied) return;
  model.profile = current;
  for (const auto& binding : setting_bindings) {
    const auto field = static_cast<std::uint8_t>(binding.field);
    if (update.fields.test(field - 1))
      model.*binding.toggle = {current.*binding.profile};
  }
}

void set_readiness(SettingsModel& model, bool account_data, bool profile_ready,
                   bool initialized) noexcept {
  model.account_data = static_cast<std::uint8_t>(account_data);
  model.profile_ready = static_cast<std::uint8_t>(profile_ready);
  model.initialized = static_cast<std::uint8_t>(initialized);
}

void set_sequence(SettingsModel& model, std::uint32_t sequence) noexcept {
  model.next_sequence = sequence;
}

void set_page(SettingsModel& model, std::uint32_t page) noexcept {
  model.page = page;
}

float advance_alpha(float alpha, float elapsed_ms, bool open) noexcept {
  constexpr double rate_per_ms = -0x1.5ea0304af4705p-6;
  const double target = open ? 1.0 : 0.0;
  const double previous = alpha;
  const double delta = std::expm1(static_cast<double>(elapsed_ms) * rate_per_ms);
  const double weight = delta > 0.0 ? 0.0 : std::min(-delta, 1.0);
  double next = previous + (target - previous) * weight;
  if (weight > 0.0 && next == previous) next = std::nextafter(previous, target);
  return static_cast<float>(next);
}

void advance(SettingsModel& model, float elapsed_ms) noexcept {
  model.alpha = advance_alpha(model.alpha, elapsed_ms, model.page == 1);
}

bool interactive(const SettingsModel& model) noexcept {
  return model.page == 1 && !(static_cast<double>(model.alpha) < 0.9);
}

bool set_field(SettingsModel& model, std::uint8_t field, bool value) noexcept {
  auto* state = state_for(model, field);
  if (!state || !interactive(model) || !model.initialized) return false;
  if (state->enabled == value) return false;
  state->enabled = value;
  state->modified = true;
  model.dirty = 1;
  return true;
}

void flush(SettingsModel& model) noexcept {
  if (!model.account_data || !model.profile_ready || !model.initialized || !model.dirty) return;
  enqueue(model);
  model.dirty = 0;
}

std::uint8_t value(const SettingsModel& model, std::uint32_t field) noexcept {
  const auto* state = state_for(model, field);
  return state ? static_cast<std::uint8_t>(state->enabled) : 0xff;
}

std::uint32_t queue_count(const SettingsModel& model) noexcept { return model.queue_size; }

const SettingsCommand* queue_peek(const SettingsModel& model, std::uint32_t index) noexcept {
  if (index >= model.queue_size) return nullptr;
  return &model.queue[(model.queue_head + index) % model.queue.size()];
}

void queue_pop(SettingsModel& model) noexcept {
  if (!model.queue_size) return;
  model.queue_head = static_cast<std::uint8_t>((model.queue_head + 1) % model.queue.size());
  --model.queue_size;
}

std::uint32_t handoff_settings_commands(
    SettingsModel& model, const SettingsCommandSink& sink) noexcept {
  if (!sink.enqueue) return 0;
  std::uint32_t accepted = 0;
  while (const auto* command = queue_peek(model, 0)) {
    const auto envelope = command->envelope();
    if (envelope.empty() || !sink.enqueue(sink.context, envelope)) break;
    queue_pop(model);
    ++accepted;
  }
  return accepted;
}

}  // namespace florr::client::ui

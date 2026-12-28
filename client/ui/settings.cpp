#include "ui/settings.hpp"

#include "net/packet_writer.hpp"

#include <algorithm>
#include <cmath>
#include <span>

namespace florr::client::ui {

namespace {

constexpr std::array setting_fields{
    SettingField::equip_drops, SettingField::receive_squad_invites,
    SettingField::hide_other_petals};

template <class Model>
auto state_for(Model& model, std::uint32_t field) noexcept
    -> decltype(&model.equip_drops) {
  switch (field) {
    case static_cast<std::uint8_t>(SettingField::equip_drops):
      return &model.equip_drops;
    case static_cast<std::uint8_t>(SettingField::receive_squad_invites):
      return &model.receive_squad_invites;
    case static_cast<std::uint8_t>(SettingField::hide_other_petals):
      return &model.hide_other_petals;
    default: return nullptr;
  }
}

void enqueue(SettingsModel& model) noexcept {
  if (model.queue_size >= model.queue.size()) __builtin_trap();
  auto& command = model.queue[(model.queue_head + model.queue_size) % model.queue.size()];
  command = {};
  command.sequence = model.next_sequence++;
  net::PacketWriter writer(std::as_writable_bytes(std::span(command.bytes)));
  if (!writer.write_varuint32(command.sequence) || !writer.write_byte(0x2b)) {
    __builtin_trap();
  }
  std::uint8_t payload_length = 1;
  for (const auto field : setting_fields) {
    if (state_for(model, static_cast<std::uint8_t>(field))->modified) {
      payload_length += 3;
    }
  }
  if (!writer.write_byte(payload_length)) __builtin_trap();
  std::uint8_t previous = 0;
  for (const auto field : setting_fields) {
    auto& state = *state_for(model, static_cast<std::uint8_t>(field));
    if (!state.modified) continue;
    const auto id = static_cast<std::uint8_t>(field);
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

void reset(SettingsModel& model) noexcept {
  model = {};
  model.equip_drops.enabled = model.receive_squad_invites.enabled = true;
  model.next_sequence = 3;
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

}  // namespace florr::client::ui

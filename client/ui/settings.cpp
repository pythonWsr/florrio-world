#include "ui/settings.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {

namespace {

constexpr std::uint8_t offset_for(std::uint32_t field) noexcept {
  switch (field) {
    case static_cast<std::uint8_t>(SettingField::equip_drops): return 0;
    case static_cast<std::uint8_t>(SettingField::receive_squad_invites): return 22;
    case static_cast<std::uint8_t>(SettingField::hide_other_petals): return 28;
    default: return 0xff;
  }
}

void enqueue(SettingsModel& model) noexcept {
  if (model.queue_size >= model.queue.size()) __builtin_trap();
  auto& command = model.queue[(model.queue_head + model.queue_size) % model.queue.size()];
  command = {};
  command.sequence = model.next_sequence++;
  const auto append = [&](std::uint8_t byte) { command.bytes[command.length++] = byte; };
  auto sequence = command.sequence;
  do {
    append(static_cast<std::uint8_t>((sequence & 127) | (sequence > 127 ? 128 : 0)));
    sequence >>= 7;
  } while (sequence);
  append(0x2b);
  std::uint8_t payload_length = 1;
  for (const std::uint8_t field : {3, 8, 11}) {
    if (model.fields[offset_for(field) + 1]) payload_length += 3;
  }
  append(payload_length);
  std::uint8_t previous = 0;
  for (const std::uint8_t field : {3, 8, 11}) {
    const auto offset = offset_for(field);
    if (!model.fields[offset + 1]) continue;
    append(static_cast<std::uint8_t>((field - previous) ^ 1));
    append(1);
    append(model.fields[offset]);
    model.fields[offset + 1] = 0;
    previous = field;
  }
  append(1);
  ++model.queue_size;
}

}  // namespace

void reset(SettingsModel& model) noexcept {
  model = {};
  model.fields[0] = model.fields[22] = 1;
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
  const auto offset = offset_for(field);
  if (offset == 0xff || !interactive(model) || !model.initialized) return false;
  const auto next = static_cast<std::uint8_t>(value);
  if (model.fields[offset] == next) return false;
  model.fields[offset] = next;
  model.fields[offset + 1] = 1;
  model.dirty = 1;
  return true;
}

void flush(SettingsModel& model) noexcept {
  if (!model.account_data || !model.profile_ready || !model.initialized || !model.dirty) return;
  enqueue(model);
  model.dirty = 0;
}

std::uint8_t value(const SettingsModel& model, std::uint32_t field) noexcept {
  const auto offset = offset_for(field);
  return offset == 0xff ? 0xff : model.fields[offset];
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

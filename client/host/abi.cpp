#include "core/experience.hpp"
#include "core/numeric.hpp"
#include "input/settings_input.hpp"
#include "ui/settings.hpp"

#include <cstdint>
#include <cstdlib>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {
florr::client::core::ExperienceState experience;
florr::client::ui::SettingsModel settings;
florr::client::input::SettingsPointer settings_pointer;
}

extern "C" {

CLIENT_EXPORT("Of") void initialize() {
  experience = {};
  florr::client::ui::reset(settings);
  florr::client::input::reset(settings_pointer);
}

CLIENT_EXPORT("Qf") void* allocate(std::uint32_t bytes) {
  return std::malloc(bytes);
}

CLIENT_EXPORT("Pf") void release(void* allocation) {
  std::free(allocation);
}

CLIENT_EXPORT("experience_update") void experience_update(std::int64_t total) {
  florr::client::core::update_experience(experience, total);
}

CLIENT_EXPORT("experience_state") const florr::client::core::ExperienceState* experience_state() {
  return &experience;
}

CLIENT_EXPORT("settings_reset") void settings_reset() {
  florr::client::ui::reset(settings);
  florr::client::input::reset(settings_pointer);
}

CLIENT_EXPORT("settings_readiness") void settings_readiness(std::uint32_t account_data,
                                                            std::uint32_t profile_ready,
                                                            std::uint32_t initialized) {
  florr::client::ui::set_readiness(settings, account_data != 0, profile_ready != 0,
                                   initialized != 0);
}

CLIENT_EXPORT("settings_sequence") void settings_sequence(std::uint32_t sequence) {
  florr::client::ui::set_sequence(settings, sequence);
}

CLIENT_EXPORT("settings_page") void settings_page(std::uint32_t page) {
  florr::client::ui::set_page(settings, page);
}

CLIENT_EXPORT("settings_advance") void settings_advance(float elapsed_ms) {
  florr::client::ui::advance(settings, elapsed_ms);
}

CLIENT_EXPORT("settings_alpha_step") float settings_alpha_step(float alpha, float elapsed_ms,
                                                                std::uint32_t open) {
  return florr::client::ui::advance_alpha(alpha, elapsed_ms, open != 0);
}

CLIENT_EXPORT("settings_flush") void settings_flush() { florr::client::ui::flush(settings); }

CLIENT_EXPORT("settings_interactive") std::uint32_t settings_interactive() {
  return florr::client::ui::interactive(settings) ? 1 : 0;
}

CLIENT_EXPORT("settings_hit") std::int32_t settings_hit(float x, float y) {
  return florr::client::input::hit(settings, x, y);
}

CLIENT_EXPORT("settings_pointer_press") std::int32_t settings_pointer_press(float x, float y) {
  return florr::client::input::press(settings_pointer, settings, x, y);
}

CLIENT_EXPORT("settings_pointer_move") std::int32_t settings_pointer_move(float x, float y) {
  return florr::client::input::move(settings_pointer, x, y);
}

CLIENT_EXPORT("settings_pointer_release") std::int32_t settings_pointer_release(float x, float y) {
  return florr::client::input::release(settings_pointer, settings, x, y);
}

CLIENT_EXPORT("settings_value") std::uint32_t settings_value(std::uint32_t field) {
  return florr::client::ui::value(settings, field);
}

CLIENT_EXPORT("settings_dirty") std::uint32_t settings_dirty() { return settings.dirty; }

CLIENT_EXPORT("settings_queue_count") std::uint32_t settings_queue_count() {
  return florr::client::ui::queue_count(settings);
}

CLIENT_EXPORT("settings_queue_read") std::uint32_t settings_queue_read(std::uint32_t index,
                                                                       std::uint8_t* destination,
                                                                       std::uint32_t capacity) {
  const auto* command = florr::client::ui::queue_peek(settings, index);
  if (!command || !destination || capacity < command->length) return 0;
  for (std::uint32_t i = 0; i < command->length; ++i) destination[i] = command->bytes[i];
  return command->length;
}

CLIENT_EXPORT("settings_queue_pop") void settings_queue_pop() {
  florr::client::ui::queue_pop(settings);
}

#if CLIENT_DIAGNOSTIC

CLIENT_EXPORT("experience_reset") void experience_reset(std::int64_t total,
                                                       std::uint32_t displayed_level,
                                                       std::int64_t remainder) {
  experience = {total, displayed_level, 0, remainder};
}

CLIENT_EXPORT("numeric_round") double numeric_round(double value) {
  return florr::client::core::round_away(value);
}

CLIENT_EXPORT("numeric_power") double numeric_power(double base, double exponent) {
  return florr::client::core::power(base, exponent);
}

CLIENT_EXPORT("experience_cost") std::int64_t experience_cost(std::uint32_t level) {
  if (level > 199) __builtin_trap();
  return florr::client::core::experience_cost(level);
}

__attribute__((import_module("a"), import_name("Ha")))
std::uint32_t host_format_time(char* destination, std::uint32_t capacity,
                               const char* format, const std::int32_t* calendar);

// a.Ha is the unchanged JS host's strftime binding. Both directions use
// caller-owned Wasm memory, including the UTF-8 format and result strings.
CLIENT_EXPORT("abi_format_year") std::uint32_t abi_format_year(char* destination,
                                                              std::uint32_t capacity,
                                                              std::int32_t year) {
  std::int32_t calendar[11]{};
  calendar[5] = year - 1900;
  calendar[3] = 1;
  calendar[4] = 0;
  return host_format_time(destination, capacity, "%Y", calendar);
}

CLIENT_EXPORT("abi_callback") std::int32_t abi_callback(std::int32_t (*callback)(std::int32_t),
                                                       std::int32_t value) {
  return callback(value);
}

CLIENT_EXPORT("abi_identity") std::int32_t abi_identity(std::int32_t value) {
  return value;
}

#endif
}

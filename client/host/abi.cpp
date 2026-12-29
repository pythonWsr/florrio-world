#include "core/experience.hpp"
#include "core/level_stats.hpp"
#include "core/tutorial_progress.hpp"
#include "host/decimal_parser_abi.hpp"
#include "core/numeric.hpp"
#include "host/semantic_runtime.hpp"
#include "input/settings_input.hpp"
#include "render/canvas_commands.hpp"
#include "render/player_byte.hpp"
#include "ui/home_toolbar.hpp"
#include "ui/settings.hpp"

#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string_view>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {
#if !defined(CLIENT_BROWSER_RUNTIME)
bool runtime_initialized{};
#endif
florr::client::core::ExperienceState experience;
florr::client::core::TutorialProgress tutorial;
florr::client::ui::SettingsModel settings;
florr::client::input::SettingsPointer settings_pointer;
florr::client::ui::HomeToolbarModel home_toolbar;
florr::client::ui::PageSelection home_selection;
florr::client::render::CanvasCommands canvas_commands;
}  // namespace

namespace {
std::string_view wasm_text(std::uint32_t pointer, std::uint32_t length) {
  const auto bytes = florr::client::core::wasm_memory().region(pointer, length);
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::uint32_t copy_wasm_text(std::string_view value, std::uint32_t destination,
                             std::uint32_t capacity) {
  if (capacity < value.size()) return 0;
  const auto bytes =
      florr::client::core::wasm_memory().region(destination, value.size());
  if (!value.empty()) std::memcpy(bytes.data(), value.data(), value.size());
  return static_cast<std::uint32_t>(value.size());
}

const florr::client::ui::HomeToolbarDescriptor* home_toolbar_descriptor(
    std::uint32_t index) {
  const auto descriptors = home_toolbar.descriptors();
  return index < descriptors.size() ? &descriptors[index] : nullptr;
}
}  // namespace

extern "C" {

#if !defined(CLIENT_BROWSER_RUNTIME)
void _initialize();
#endif
void account_authorization_reset();
#if defined(CLIENT_BROWSER_RUNTIME)
void client_keyboard_reset();
#endif
void web_render_reset();

CLIENT_EXPORT("Of") void initialize() {
#if !defined(CLIENT_BROWSER_RUNTIME)
  // The existing host enters through Of rather than the reactor entry point.
  if (!runtime_initialized) {
    runtime_initialized = true;
    _initialize();
  }
#endif
  florr::client::host::reset_localization_runtime();
  florr::client::host::reset_web_cache_runtime();
  florr::client::host::reset_world_state_runtime();
  web_render_reset();
  florr::client::render::reset_commands();
  account_authorization_reset();
#if defined(CLIENT_BROWSER_RUNTIME)
  client_keyboard_reset();
#endif
  experience = {};
  tutorial = {};
  florr::client::ui::reset(settings);
  florr::client::input::reset(settings_pointer);
  home_toolbar.reset();
  home_selection = {};
  canvas_commands.reset();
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

CLIENT_EXPORT("level_growth") double level_growth(std::uint32_t level,
                                                   std::uint32_t training_mode) {
  return florr::client::core::level_growth(level, training_mode != 0);
}

CLIENT_EXPORT("level_base_health") std::int32_t level_base_health(
    std::uint32_t level, std::uint32_t training_mode) {
  return florr::client::core::level_base_health(level, training_mode != 0);
}

CLIENT_EXPORT("level_body_damage") double level_body_damage(
    std::uint32_t level, std::uint32_t training_mode) {
  return florr::client::core::level_body_damage(level, training_mode != 0);
}

CLIENT_EXPORT("level_health_with_talent") std::int32_t level_health_with_talent(
    std::uint32_t level, std::uint32_t health_rank,
    std::uint32_t training_mode) {
  return florr::client::core::level_health_with_talent(
      level, health_rank, training_mode != 0);
}

CLIENT_EXPORT("tutorial_reset") void tutorial_reset() {
  tutorial = {};
}

CLIENT_EXPORT("tutorial_restore") void tutorial_restore(std::uint32_t key,
                                                        std::uint32_t length,
                                                        std::uint32_t present) {
  tutorial = present
      ? florr::client::core::restore_tutorial(wasm_text(key, length))
      : florr::client::core::restore_tutorial(std::nullopt);
}

CLIENT_EXPORT("tutorial_stage") std::uint32_t tutorial_stage() {
  return static_cast<std::uint32_t>(tutorial.stage);
}

CLIENT_EXPORT("tutorial_active") std::uint32_t tutorial_active() {
  return tutorial.active ? 1u : 0u;
}

CLIENT_EXPORT("tutorial_skip_completed") std::uint32_t tutorial_skip_completed() {
  return tutorial.skip_completed_achievements ? 1u : 0u;
}

CLIENT_EXPORT("tutorial_advance_requested") std::uint32_t
tutorial_advance_requested() {
  return tutorial.advance_requested ? 1u : 0u;
}

CLIENT_EXPORT("tutorial_request_advance") void tutorial_request_advance() {
  tutorial.advance_requested = true;
}

CLIENT_EXPORT("tutorial_advance") std::uint32_t tutorial_advance(
    std::uint32_t account_ready, std::uint32_t completion) {
  return florr::client::core::advance_tutorial_achievement(
             tutorial, {account_ready != 0, static_cast<std::uint8_t>(completion)})
      ? 1u
      : 0u;
}

CLIENT_EXPORT("tutorial_finish") std::uint32_t tutorial_finish(
    std::uint32_t confirmed) {
  return florr::client::core::finish_tutorial(tutorial, confirmed != 0) ? 1u : 0u;
}

CLIENT_EXPORT("tutorial_saved_key_size") std::uint32_t tutorial_saved_key_size() {
  return static_cast<std::uint32_t>(
      florr::client::core::tutorial_saved_key(tutorial).size());
}

CLIENT_EXPORT("tutorial_saved_key_copy") std::uint32_t tutorial_saved_key_copy(
    std::uint32_t destination, std::uint32_t capacity) {
  return copy_wasm_text(florr::client::core::tutorial_saved_key(tutorial),
                        destination, capacity);
}

CLIENT_EXPORT("tutorial_storage_key_copy") std::uint32_t tutorial_storage_key_copy(
    std::uint32_t destination, std::uint32_t capacity) {
  return copy_wasm_text(florr::client::core::tutorial_storage_key(), destination,
                        capacity);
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

CLIENT_EXPORT("canvas_reset") void canvas_reset() { canvas_commands.reset(); }

CLIENT_EXPORT("canvas_clear") void canvas_clear() { canvas_commands.clear(); }

CLIENT_EXPORT("canvas_command_size") std::uint32_t canvas_command_size() {
  return static_cast<std::uint32_t>(canvas_commands.command_size());
}

CLIENT_EXPORT("canvas_command_data") const std::byte* canvas_command_data() {
  return canvas_commands.command_data();
}

CLIENT_EXPORT("canvas_create_surface_from_element") std::uint32_t
canvas_create_surface_from_element(std::uint32_t element,
                                    std::uint32_t length,
                                    std::uint32_t alpha) {
  return canvas_commands.create_surface_from_element(wasm_text(element, length),
                                                      alpha != 0);
}

CLIENT_EXPORT("canvas_release_surface") void canvas_release_surface(
    std::uint32_t surface) {
  canvas_commands.release_surface(surface);
}

CLIENT_EXPORT("canvas_set_fill_color") void canvas_set_fill_color(
    std::uint32_t context, std::uint32_t red, std::uint32_t green,
    std::uint32_t blue) {
  canvas_commands.set_fill_color(context, red, green, blue);
}

CLIENT_EXPORT("canvas_fill_rect") void canvas_fill_rect(
    std::uint32_t context, float x, float y, float width, float height) {
  canvas_commands.fill_rect(context, {x, y, width, height});
}

CLIENT_EXPORT("canvas_load_image") std::uint32_t canvas_load_image(
    std::uint32_t source, std::uint32_t source_length,
    std::uint32_t embedded, std::uint32_t embedded_length) {
  return canvas_commands.load_image(
      wasm_text(source, source_length),
      florr::client::core::wasm_memory().region(embedded, embedded_length));
}

CLIENT_EXPORT("canvas_release_image") void canvas_release_image(
    std::uint32_t image) {
  canvas_commands.release_image(image);
}

CLIENT_EXPORT("canvas_save") void canvas_save(std::uint32_t context) {
  canvas_commands.save(context);
}

CLIENT_EXPORT("canvas_restore") void canvas_restore(std::uint32_t context) {
  canvas_commands.restore(context);
}

CLIENT_EXPORT("canvas_fill_text") void canvas_fill_text(std::uint32_t context,
                                                        const char* text,
                                                        std::uint32_t length,
                                                        float x, float y) {
  canvas_commands.fill_text(
      context, std::string_view(text, static_cast<std::size_t>(length)), x, y);
}

CLIENT_EXPORT("canvas_create_path") std::uint32_t canvas_create_path() {
  return canvas_commands.create_path();
}

CLIENT_EXPORT("canvas_release_path") void canvas_release_path(
    std::uint32_t path) {
  canvas_commands.release_path(path);
}

CLIENT_EXPORT("home_toolbar_reset") void home_toolbar_reset() {
  home_toolbar.reset();
  home_selection = {};
}

CLIENT_EXPORT("home_toolbar_count") std::uint32_t home_toolbar_count() {
  return static_cast<std::uint32_t>(home_toolbar.descriptors().size());
}

CLIENT_EXPORT("home_toolbar_page") std::uint32_t home_toolbar_page(
    std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? descriptor->page : 0;
}

CLIENT_EXPORT("home_toolbar_group") std::uint32_t home_toolbar_group(
    std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? static_cast<std::uint32_t>(descriptor->group) : 0;
}

CLIENT_EXPORT("home_toolbar_category") std::uint32_t home_toolbar_category(
    std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? static_cast<std::uint32_t>(descriptor->category) : 0;
}

CLIENT_EXPORT("home_toolbar_shortcut") std::uint32_t home_toolbar_shortcut(
    std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? descriptor->shortcut : 0;
}

CLIENT_EXPORT("home_toolbar_shortcut_enabled") std::uint32_t
home_toolbar_shortcut_enabled(std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor && descriptor->shortcut_enabled ? 1u : 0u;
}

CLIENT_EXPORT("home_toolbar_dynamic_title") std::uint32_t
home_toolbar_dynamic_title(std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor && descriptor->dynamic_title ? 1u : 0u;
}

CLIENT_EXPORT("home_toolbar_title_size") std::uint32_t
home_toolbar_title_size(std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? static_cast<std::uint32_t>(descriptor->title_key.size())
                    : 0;
}

CLIENT_EXPORT("home_toolbar_title_copy") std::uint32_t home_toolbar_title_copy(
    std::uint32_t index, std::uint32_t destination, std::uint32_t capacity) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? copy_wasm_text(descriptor->title_key, destination, capacity)
                    : 0;
}

CLIENT_EXPORT("home_toolbar_action_url_size") std::uint32_t
home_toolbar_action_url_size(std::uint32_t index) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? static_cast<std::uint32_t>(descriptor->action_url.size())
                    : 0;
}

CLIENT_EXPORT("home_toolbar_action_url_copy") std::uint32_t
home_toolbar_action_url_copy(std::uint32_t index, std::uint32_t destination,
                             std::uint32_t capacity) {
  const auto* descriptor = home_toolbar_descriptor(index);
  return descriptor ? copy_wasm_text(descriptor->action_url, destination, capacity)
                    : 0;
}

CLIENT_EXPORT("home_toolbar_alpha") float home_toolbar_alpha(
    std::uint32_t index) {
  return home_toolbar.alpha(index);
}

CLIENT_EXPORT("home_toolbar_alpha_step") float home_toolbar_alpha_step(
    std::uint32_t index, double delta_ms, std::uint32_t outer_gate,
    std::uint32_t live_gate, std::uint32_t category_gate,
    std::uint32_t item_gate_present, std::uint32_t item_gate) {
  const std::optional<bool> gate =
      item_gate_present ? std::optional(item_gate != 0) : std::nullopt;
  home_toolbar.update_alpha(
      index, {outer_gate != 0, live_gate != 0, category_gate != 0, gate,
              delta_ms});
  return home_toolbar.alpha(index);
}

CLIENT_EXPORT("home_toolbar_activate") std::uint32_t home_toolbar_activate(
    std::uint32_t index, std::uint32_t generation,
    std::uint32_t current_generation, std::uint32_t primary_released,
    std::uint32_t shortcut_pressed) {
  return home_toolbar.activate(
             index, home_selection, {current_generation},
             {{generation}, primary_released != 0, shortcut_pressed != 0})
             ? 1u
             : 0u;
}

CLIENT_EXPORT("home_toolbar_shortcut_activate") std::uint32_t
home_toolbar_shortcut_activate(std::uint32_t native_code) {
  return home_toolbar.activate_shortcut(native_code, home_selection) ? 1u : 0u;
}

CLIENT_EXPORT("home_toolbar_current_page") std::uint32_t
home_toolbar_current_page() {
  return home_selection.current;
}

// Semantic decimal parsing boundary. The input is a caller-owned UTF-8/ASCII
// byte range and the result record is written in caller-owned Wasm memory;
// no parser scratch frame or frozen data address is exposed.
CLIENT_EXPORT("decimal_parse_signed32") void decimal_parse_signed32(
    std::uint32_t result, std::uint32_t input, std::uint32_t length,
    std::uint32_t value) {
  auto memory = florr::client::core::wasm_memory();
  florr::client::core::parse_signed_decimal32(memory, result, input, input + length,
                                               value, 0);
}

#if CLIENT_DIAGNOSTIC

CLIENT_EXPORT("experience_reset") void experience_reset(std::int64_t total,
                                                       std::uint32_t displayed_level,
                                                       std::int64_t remainder) {
  experience = {total, displayed_level, remainder};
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

#if !defined(CLIENT_BROWSER_RUNTIME)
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
#endif

CLIENT_EXPORT("abi_callback") std::int32_t abi_callback(std::int32_t (*callback)(std::int32_t),
                                                       std::int32_t value) {
  return callback(value);
}

CLIENT_EXPORT("abi_identity") std::int32_t abi_identity(std::int32_t value) {
  return value;
}

#endif
}

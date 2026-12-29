#include "browser/settings_preferences_host.hpp"

#include <utility>

namespace florr::client::browser {

bool SettingsPreferencesHost::set(
    emscripten::val available, emscripten::val read, emscripten::val write,
    emscripten::val remove, emscripten::val schedule) {
  if (ready()) return false;
  for (const auto* callback : {&available, &read, &write, &remove, &schedule}) {
    if (callback->typeOf().as<std::string>() != "function") return false;
  }
  available_ = std::move(available);
  read_ = std::move(read);
  write_ = std::move(write);
  remove_ = std::move(remove);
  schedule_ = std::move(schedule);
  return true;
}

void SettingsPreferencesHost::clear() noexcept {
  available_ = emscripten::val::undefined();
  read_ = emscripten::val::undefined();
  write_ = emscripten::val::undefined();
  remove_ = emscripten::val::undefined();
  schedule_ = emscripten::val::undefined();
}

ui::SettingsPreferenceStorageHost SettingsPreferencesHost::storage_host()
    noexcept {
  return {
      this,
      [](void* context) {
        return static_cast<SettingsPreferencesHost*>(context)->available();
      },
      [](void* context, ui::SettingsPreferenceKey key) {
        return static_cast<SettingsPreferencesHost*>(context)->read(key);
      },
      [](void* context, ui::SettingsPreferenceKey key, std::string_view value) {
        static_cast<SettingsPreferencesHost*>(context)->write(key, value);
      },
      [](void* context, ui::SettingsPreferenceKey key) {
        static_cast<SettingsPreferencesHost*>(context)->remove(key);
      }};
}

bool SettingsPreferencesHost::available() {
  if (!ready()) __builtin_trap();
  return available_().as<bool>();
}

std::optional<std::string> SettingsPreferencesHost::read(
    ui::SettingsPreferenceKey key) {
  const auto value = read_(std::string(ui::settings_preference_storage_name(key)));
  if (value.typeOf().as<std::string>() != "string") return std::nullopt;
  auto text = value.as<std::string>();
  const auto terminator = text.find('\0');
  if (terminator != std::string::npos) text.resize(terminator);
  return text;
}

void SettingsPreferencesHost::write(ui::SettingsPreferenceKey key,
                                    std::string_view value) {
  write_(std::string(ui::settings_preference_storage_name(key)),
         std::string(value));
}

void SettingsPreferencesHost::remove(ui::SettingsPreferenceKey key) {
  remove_(std::string(ui::settings_preference_storage_name(key)));
}

void SettingsPreferencesHost::schedule_local_save(std::uint32_t delay_ms) {
  if (!ready()) __builtin_trap();
  schedule_(delay_ms);
}

}  // namespace florr::client::browser

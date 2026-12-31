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
  if (!storage_.set(std::move(available), std::move(read), std::move(write),
                    std::move(remove))) return false;
  schedule_ = std::move(schedule);
  return true;
}

void SettingsPreferencesHost::clear() noexcept {
  storage_.clear();
  schedule_ = emscripten::val::undefined();
}

ui::SettingsPreferenceStorageHost SettingsPreferencesHost::storage_host()
    noexcept {
  return {
      this,
      [](void* context) {
        return static_cast<SettingsPreferencesHost*>(context)->storage_.available();
      },
      [](void* context, ui::SettingsPreferenceKey key) {
        return static_cast<SettingsPreferencesHost*>(context)->storage_.read(
            ui::settings_preference_storage_name(key));
      },
      [](void* context, ui::SettingsPreferenceKey key, std::string_view value) {
        static_cast<SettingsPreferencesHost*>(context)->storage_.write(
            ui::settings_preference_storage_name(key), value);
      },
      [](void* context, ui::SettingsPreferenceKey key) {
        static_cast<SettingsPreferencesHost*>(context)->storage_.remove(
            ui::settings_preference_storage_name(key));
      }};
}

core::LocalStorageHost SettingsPreferencesHost::local_storage_host() noexcept {
  return storage_.host();
}

void SettingsPreferencesHost::schedule_local_save(std::uint32_t delay_ms) {
  if (!ready()) __builtin_trap();
  schedule_(delay_ms);
}

}  // namespace florr::client::browser

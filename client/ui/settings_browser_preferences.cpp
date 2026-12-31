#include "ui/settings_browser_preferences.hpp"

namespace florr::client::ui {

SettingsBrowserPreferences::SettingsBrowserPreferences(
    SettingsPreferenceStorageHost storage,
    SettingsPreferencesCallbacks callbacks)
    : store_(storage),
      local_record_(),
      preferences_(store_, local_record_.codec(), callbacks) {}

SettingsBrowserPreferences::SettingsBrowserPreferences(
    core::LocalStorage& storage, SettingsPreferencesCallbacks callbacks)
    : store_(storage),
      local_record_(),
      preferences_(store_, local_record_.codec(), callbacks) {}

SettingsLocalLoadResult SettingsBrowserPreferences::initialize_local_record() {
  if (!initial_load_) initial_load_ = preferences_.load_local_record();
  return *initial_load_;
}

}  // namespace florr::client::ui

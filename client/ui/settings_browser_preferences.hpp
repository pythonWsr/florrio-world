#pragma once

#include "ui/settings_local_record.hpp"
#include "ui/settings_preferences.hpp"

#include <optional>

namespace florr::client::ui {

class SettingsBrowserPreferences {
 public:
  SettingsBrowserPreferences(SettingsPreferenceStorageHost storage,
                             SettingsPreferencesCallbacks callbacks);
  SettingsBrowserPreferences(core::LocalStorage& storage,
                             SettingsPreferencesCallbacks callbacks);
  SettingsBrowserPreferences(const SettingsBrowserPreferences&) = delete;
  SettingsBrowserPreferences& operator=(const SettingsBrowserPreferences&) =
      delete;
  SettingsBrowserPreferences(SettingsBrowserPreferences&&) = delete;
  SettingsBrowserPreferences& operator=(SettingsBrowserPreferences&&) = delete;

  // Initialize before constructing dropdown selections, once per owner lifetime.
  SettingsLocalLoadResult initialize_local_record();
  bool initialized() const noexcept { return initial_load_.has_value(); }

  SettingsPreferenceStore& store() noexcept { return store_; }
  SettingsPreferencesOwner& preferences() noexcept { return preferences_; }
  const SettingsPreferencesOwner& preferences() const noexcept {
    return preferences_;
  }
  const SettingsLocalRecordOwner& local_record() const noexcept {
    return local_record_;
  }

 private:
  SettingsPreferenceStore store_;
  SettingsLocalRecordOwner local_record_;
  SettingsPreferencesOwner preferences_;
  std::optional<SettingsLocalLoadResult> initial_load_;
};

}  // namespace florr::client::ui

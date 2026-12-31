#pragma once

#include "browser/local_storage_host.hpp"
#include "ui/settings_preferences.hpp"

#include <emscripten/val.h>

#include <cstdint>
namespace florr::client::browser {

class SettingsPreferencesHost {
 public:
  SettingsPreferencesHost() = default;
  SettingsPreferencesHost(const SettingsPreferencesHost&) = delete;
  SettingsPreferencesHost& operator=(const SettingsPreferencesHost&) = delete;
  SettingsPreferencesHost(SettingsPreferencesHost&&) = delete;
  SettingsPreferencesHost& operator=(SettingsPreferencesHost&&) = delete;

  bool set(emscripten::val available, emscripten::val read,
           emscripten::val write, emscripten::val remove,
           emscripten::val schedule);
  void clear() noexcept;
  bool ready() const noexcept { return storage_.ready(); }
  ui::SettingsPreferenceStorageHost storage_host() noexcept;
  core::LocalStorageHost local_storage_host() noexcept;
  void schedule_local_save(std::uint32_t delay_ms);

 private:
  LocalStorageHost storage_;
  emscripten::val schedule_{emscripten::val::undefined()};
};

}  // namespace florr::client::browser

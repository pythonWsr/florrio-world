#pragma once

#include "ui/settings_preferences.hpp"

#include <emscripten/val.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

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
  bool ready() const noexcept { return !available_.isUndefined(); }
  ui::SettingsPreferenceStorageHost storage_host() noexcept;
  void schedule_local_save(std::uint32_t delay_ms);

 private:
  bool available();
  std::optional<std::string> read(ui::SettingsPreferenceKey key);
  void write(ui::SettingsPreferenceKey key, std::string_view value);
  void remove(ui::SettingsPreferenceKey key);

  emscripten::val available_{emscripten::val::undefined()};
  emscripten::val read_{emscripten::val::undefined()};
  emscripten::val write_{emscripten::val::undefined()};
  emscripten::val remove_{emscripten::val::undefined()};
  emscripten::val schedule_{emscripten::val::undefined()};
};

}  // namespace florr::client::browser

#include "browser/settings_preferences_host.hpp"
#include "ui/settings_browser_preferences.hpp"
#include "ui/settings_dropdown.hpp"

#include <emscripten/bind.h>

#include <cstdint>
#include <string>
#include <utility>

namespace {

namespace browser = florr::client::browser;
namespace ui = florr::client::ui;

class SettingsBrowserPreferencesDriver {
 public:
  SettingsBrowserPreferencesDriver()
      : preferences_(
            host_.storage_host(),
            {this,
             [](void* context, std::uint32_t delay) {
               static_cast<SettingsBrowserPreferencesDriver*>(context)
                   ->host_.schedule_local_save(delay);
             },
             [](void* context, const ui::SettingsRealmPreferences&) {
               ++static_cast<SettingsBrowserPreferencesDriver*>(context)
                     ->realm_preparations_;
             }}) {}

  bool set_host(emscripten::val available, emscripten::val read,
                emscripten::val write, emscripten::val remove,
                emscripten::val schedule) {
    return host_.set(std::move(available), std::move(read), std::move(write),
                     std::move(remove), std::move(schedule));
  }
  unsigned initialize() {
    return static_cast<unsigned>(preferences_.initialize_local_record());
  }
  bool select_quality(std::uint32_t selected) {
    return preferences_.preferences().select_quality_index(selected);
  }
  bool select_language(const std::string& locale) {
    return preferences_.preferences().select_language({locale});
  }
  unsigned select_realm(std::uint32_t selected, const std::string& realm) {
    return static_cast<unsigned>(
        preferences_.preferences().select_realm(selected, {realm}));
  }
  unsigned deliver_save() {
    return static_cast<unsigned>(
        preferences_.preferences().save_local_record());
  }
  emscripten::val snapshot() const {
    const auto& state = preferences_.preferences().state();
    auto result = emscripten::val::object();
    result.set("initialized", preferences_.initialized());
    result.set("quality", state.local.quality);
    result.set("scale", state.local.scale);
    result.set("dirty", state.local_save_dirty);
    result.set("realm", state.realm.realm);
    result.set("previousSelection", state.realm.previous_selection);
    result.set("realmPreparations", realm_preparations_);
    auto favorites = emscripten::val::array();
    unsigned index{};
    for (const auto& favorite : preferences_.local_record().favorite_values())
      favorites.set(index++, favorite);
    result.set("favorites", favorites);
    return result;
  }

 private:
  browser::SettingsPreferencesHost host_;
  ui::SettingsBrowserPreferences preferences_;
  unsigned realm_preparations_{};
};

}  // namespace

EMSCRIPTEN_BINDINGS(settings_browser_preferences_test) {
  emscripten::class_<SettingsBrowserPreferencesDriver>(
      "SettingsBrowserPreferencesDriver")
      .constructor<>()
      .function("setSettingsPreferencesHost",
                &SettingsBrowserPreferencesDriver::set_host)
      .function("initialize", &SettingsBrowserPreferencesDriver::initialize)
      .function("selectQuality", &SettingsBrowserPreferencesDriver::select_quality)
      .function("selectLanguage", &SettingsBrowserPreferencesDriver::select_language)
      .function("selectRealm", &SettingsBrowserPreferencesDriver::select_realm)
      .function("settingsLocalSaveTimer",
                &SettingsBrowserPreferencesDriver::deliver_save)
      .function("snapshot", &SettingsBrowserPreferencesDriver::snapshot);
}

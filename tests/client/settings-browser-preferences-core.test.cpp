#include "ui/settings_browser_preferences.hpp"
#include "ui/settings_dropdown.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ui = florr::client::ui;

namespace {

struct Fixture {
  std::array<std::optional<std::string>, 3> saved{};
  std::vector<std::string> events;
  bool available{true};
  bool fail_read{};
  bool fail_write{};
  unsigned capabilities{};
  unsigned reads{};
  unsigned writes{};
  unsigned scheduled{};
  unsigned prepared{};

  ui::SettingsPreferenceStorageHost storage() {
    return {
        this,
        [](void* context) {
          auto& self = *static_cast<Fixture*>(context);
          ++self.capabilities;
          self.events.emplace_back("available");
          return self.available;
        },
        [](void* context, ui::SettingsPreferenceKey key) {
          auto& self = *static_cast<Fixture*>(context);
          ++self.reads;
          self.events.emplace_back("read");
#if defined(__cpp_exceptions)
          if (self.fail_read) throw 37;
#endif
          auto value = self.saved.at(static_cast<std::size_t>(key));
          if (value && value->empty()) value.reset();
          return value;
        },
        [](void* context, ui::SettingsPreferenceKey key, std::string_view value) {
          auto& self = *static_cast<Fixture*>(context);
          ++self.writes;
          self.events.emplace_back("write");
#if defined(__cpp_exceptions)
          if (self.fail_write) throw 41;
#endif
          self.saved.at(static_cast<std::size_t>(key)) = std::string(value);
        },
        [](void* context, ui::SettingsPreferenceKey key) {
          auto& self = *static_cast<Fixture*>(context);
          self.events.emplace_back("remove");
          self.saved.at(static_cast<std::size_t>(key)).reset();
        }};
  }

  ui::SettingsPreferencesCallbacks callbacks() {
    return {
        this,
        [](void* context, std::uint32_t delay) {
          assert(delay == 0);
          auto& self = *static_cast<Fixture*>(context);
          ++self.scheduled;
          self.events.emplace_back("schedule");
        },
        [](void* context, const ui::SettingsRealmPreferences& realm) {
          auto& self = *static_cast<Fixture*>(context);
          ++self.prepared;
          assert(realm.reconnect_requested);
          self.events.emplace_back("prepare");
        }};
  }
};

void initialize_once_preserves_pending_values_and_favorites() {
  Fixture fixture;
  fixture.saved[1] = "AgAAgD8FYQBiAGEAYwBhAA==";
  ui::SettingsBrowserPreferences owner(fixture.storage(), fixture.callbacks());
  assert(!owner.initialized());
  assert(owner.initialize_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(owner.initialized());
  assert(fixture.capabilities == 1 && fixture.reads == 1);
  assert(owner.local_record().favorite_count() == 3);
  assert(owner.preferences().select_quality_index(1));
  assert(owner.preferences().select_quality_index(0));
  assert(fixture.scheduled == 1);

  fixture.saved[1] = "AAAAAAAA";
  assert(owner.initialize_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(fixture.capabilities == 1 && fixture.reads == 1);
  assert(owner.preferences().state().local.quality == 0);
  assert(owner.preferences().state().local.scale == 1.0f);
  assert(owner.preferences().state().local_save_dirty);
  for (const auto* favorite : {"a", "b", "c"})
    assert(owner.local_record().contains_favorite(favorite));

  assert(owner.preferences().save_local_record() ==
         ui::SettingsLocalSaveResult::completed);
  assert(!owner.preferences().state().local_save_dirty);
  ui::SettingsLocalRecordOwner restored;
  const auto local = restored.decode(*fixture.saved[1]);
  assert(local.quality == 0 && local.scale == 1.0f);
  assert(restored.favorite_count() == 3);
  for (const auto* favorite : {"a", "b", "c"})
    assert(restored.contains_favorite(favorite));
}

void defaults_are_initialized_only_once() {
  for (unsigned kind = 0; kind < 3; ++kind) {
    Fixture fixture;
    if (kind == 1) fixture.saved[1] = "";
    if (kind == 2) fixture.available = false;
    ui::SettingsBrowserPreferences owner(fixture.storage(), fixture.callbacks());
    assert(owner.initialize_local_record() ==
           ui::SettingsLocalLoadResult::defaults);
    assert(owner.local_record().favorite_count() == 1);
    assert(owner.local_record().contains_favorite(""));
    assert(owner.preferences().state().local.quality == 2);
    assert(owner.preferences().state().local.scale == 1.0f);
    assert(owner.preferences().select_quality_index(1));
    assert(owner.initialize_local_record() ==
           ui::SettingsLocalLoadResult::defaults);
    assert(owner.preferences().state().local.quality == 1);
    assert(owner.preferences().state().local_save_dirty);
    assert(fixture.capabilities == 1);
    assert(fixture.reads == (kind == 2 ? 0u : 1u));
    assert(owner.preferences().save_local_record() ==
           ui::SettingsLocalSaveResult::completed);
    assert(owner.store().read(ui::SettingsPreferenceKey::local_record) ==
           "AQAAgD8BAA==");
  }
}

void present_empty_records_are_not_missing_records() {
  Fixture fixture;
  auto storage = fixture.storage();
  storage.read = [](void* context, ui::SettingsPreferenceKey) {
    ++static_cast<Fixture*>(context)->reads;
    return std::optional<std::string>{""};
  };
  ui::SettingsBrowserPreferences owner(storage, fixture.callbacks());
  assert(owner.initialize_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(owner.preferences().state().local.quality == 0);
  assert(owner.preferences().state().local.scale == 0.0f);
  assert(owner.local_record().favorite_count() == 0);
  assert(owner.store().read(ui::SettingsPreferenceKey::local_record) == "");
  assert(fixture.reads == 1);
}

void realm_preparation_remains_an_injected_cpp_effect() {
  Fixture fixture;
  ui::SettingsBrowserPreferences owner(fixture.storage(), fixture.callbacks());
  (void)owner.initialize_local_record();
  auto state = owner.preferences().state();
  state.realm.realm = "vultr-miami";
  state.realm.realm_nonempty = true;
  state.realm.forced_server_override = "forced";
  owner.preferences().restore_state(state);
  fixture.events.clear();
  assert(owner.preferences().select_realm(1, {"vultr-miami"}) ==
         ui::SettingsRealmChange::preference_stored);
  assert(fixture.prepared == 0);
  assert(owner.preferences().state().realm.forced_server_override == "forced");
  assert(fixture.events == std::vector<std::string>{"write"});
  fixture.events.clear();
  assert(owner.preferences().select_realm(2, {"vultr-frankfurt"}) ==
         ui::SettingsRealmChange::reconnect_prepared);
  assert(fixture.prepared == 1);
  assert(fixture.events == (std::vector<std::string>{"write", "prepare"}));
  assert(owner.preferences().state().realm.forced_server_override.empty());
}

#if defined(__cpp_exceptions)
void failed_startup_is_retryable_and_failed_save_is_not_rolled_back() {
  Fixture fixture;
  fixture.saved[1] = "AgAAgD8BYWJjAA==";
  fixture.fail_read = true;
  ui::SettingsBrowserPreferences owner(fixture.storage(), fixture.callbacks());
  try {
    (void)owner.initialize_local_record();
    assert(false);
  } catch (int error) {
    assert(error == 37);
  }
  assert(!owner.initialized());
  assert(fixture.capabilities == 1 && fixture.reads == 1);
  fixture.fail_read = false;
  assert(owner.initialize_local_record() == ui::SettingsLocalLoadResult::decoded);
  assert(fixture.capabilities == 1 && fixture.reads == 2);
  assert(owner.local_record().contains_favorite("abc"));
  assert(owner.preferences().select_quality_index(1));
  fixture.fail_write = true;
  try {
    (void)owner.preferences().save_local_record();
    assert(false);
  } catch (int error) {
    assert(error == 41);
  }
  assert(!owner.preferences().state().local_save_dirty);
  assert(fixture.saved[1] == "AgAAgD8BYWJjAA==");
  assert(owner.store().read(ui::SettingsPreferenceKey::local_record) ==
         "AQAAgD8BYWJjAA==");
  assert(owner.preferences().save_local_record() ==
         ui::SettingsLocalSaveResult::completed);
  assert(fixture.writes == 1);
}
#endif

}  // namespace

int main() {
  initialize_once_preserves_pending_values_and_favorites();
  defaults_are_initialized_only_once();
  present_empty_records_are_not_missing_records();
  realm_preparation_remains_an_injected_cpp_effect();
#if defined(__cpp_exceptions)
  failed_startup_is_retryable_and_failed_save_is_not_rolled_back();
#endif
}

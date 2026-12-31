#include "ui/settings_preferences.hpp"

#include "ui/settings_dropdown.hpp"

#include <utility>

namespace florr::client::ui {
namespace {

SettingsPreferenceKey preference_key(std::string_view name) {
  for (auto key : {SettingsPreferenceKey::realm,
                   SettingsPreferenceKey::local_record,
                   SettingsPreferenceKey::language}) {
    if (settings_preference_storage_name(key) == name) return key;
  }
  __builtin_trap();
}

}  // namespace

std::string_view settings_preference_storage_name(
    SettingsPreferenceKey key) noexcept {
  switch (key) {
    case SettingsPreferenceKey::realm:
      return "florrio_realm";
    case SettingsPreferenceKey::local_record:
      return "florrio_settings";
    case SettingsPreferenceKey::language:
      return "florrio_lang";
  }
  return {};
}

SettingsPreferenceStore::SettingsPreferenceStore(
    SettingsPreferenceStorageHost host)
    : host_(host) {
  if (!host_.available || !host_.read || !host_.write || !host_.remove)
    __builtin_trap();
  owned_storage_.emplace(core::LocalStorageHost{
      this,
      [](void* context) {
        auto& host = static_cast<SettingsPreferenceStore*>(context)->host_;
        return host.available(host.context);
      },
      [](void* context, std::string_view name) {
        auto& host = static_cast<SettingsPreferenceStore*>(context)->host_;
        return host.read(host.context, preference_key(name));
      },
      [](void* context, std::string_view name, std::string_view value) {
        auto& host = static_cast<SettingsPreferenceStore*>(context)->host_;
        host.write(host.context, preference_key(name), value);
      },
      [](void* context, std::string_view name) {
        auto& host = static_cast<SettingsPreferenceStore*>(context)->host_;
        host.remove(host.context, preference_key(name));
      }});
  storage_ = &*owned_storage_;
}

SettingsPreferenceStore::SettingsPreferenceStore(core::LocalStorage& storage)
    noexcept : storage_(&storage) {}

std::optional<std::string> SettingsPreferenceStore::read(
    SettingsPreferenceKey key) {
  return storage_->read(settings_preference_storage_name(key));
}

void SettingsPreferenceStore::write(SettingsPreferenceKey key,
                                    std::string_view value) {
  storage_->write(settings_preference_storage_name(key), value);
}

void SettingsPreferenceStore::remove(SettingsPreferenceKey key) {
  storage_->remove(settings_preference_storage_name(key));
}

SettingsPreferencesOwner::SettingsPreferencesOwner(
    SettingsPreferenceStore& store, SettingsLocalRecordCodec codec,
    SettingsPreferencesCallbacks callbacks)
    : store_(store), codec_(codec), callbacks_(callbacks) {}

void SettingsPreferencesOwner::restore_state(SettingsPreferencesState state) {
  state_ = std::move(state);
}

SettingsLocalLoadResult SettingsPreferencesOwner::load_local_record() {
  state_.local = {};
  state_.local_save_dirty = false;
  const auto saved = store_.read(SettingsPreferenceKey::local_record);
  if (!saved) return SettingsLocalLoadResult::defaults;
  if (!codec_.decode) return SettingsLocalLoadResult::codec_unavailable;
  state_.local = codec_.decode(codec_.context, *saved);
  return SettingsLocalLoadResult::decoded;
}

SettingsRealmChange SettingsPreferencesOwner::select_realm(
    std::uint32_t selected, const SettingsRealmChoice& choice) {
  auto& realm = state_.realm;
  if (selected == realm.previous_selection)
    return SettingsRealmChange::unchanged;
  realm.previous_selection = selected;
  store_.write(SettingsPreferenceKey::realm, choice.realm);
  if (choice.realm == realm.realm)
    return SettingsRealmChange::preference_stored;
  realm.realm = choice.realm;
  realm.realm_nonempty = !realm.realm.empty();
  realm.forced_server_override.clear();
  realm.reconnect_requested = true;
  if (!callbacks_.prepare_realm_connection) __builtin_trap();
  callbacks_.prepare_realm_connection(callbacks_.context, realm);
  return SettingsRealmChange::reconnect_prepared;
}

bool SettingsPreferencesOwner::select_quality(SettingsQuality quality) {
  return select_quality_index(static_cast<std::uint8_t>(quality));
}

bool SettingsPreferencesOwner::select_quality_index(std::uint32_t selected) {
  const auto quality = static_cast<std::uint8_t>(selected);
  if (state_.local.quality == quality) return false;
  state_.local.quality = quality;
  if (state_.local_save_dirty) return true;
  state_.local_save_dirty = true;
  if (!callbacks_.schedule_local_save) __builtin_trap();
  callbacks_.schedule_local_save(callbacks_.context, 0);
  return true;
}

bool SettingsPreferencesOwner::select_language(
    const SettingsLanguageChoice& choice) {
  const auto saved = store_.read(SettingsPreferenceKey::language);
  if (choice.locale.empty()) {
    if (!saved) return false;
    store_.remove(SettingsPreferenceKey::language);
    return true;
  }
  if (saved && *saved == choice.locale) return false;
  store_.write(SettingsPreferenceKey::language, choice.locale);
  return true;
}

SettingsLocalSaveResult SettingsPreferencesOwner::save_local_record() {
  state_.local_save_dirty = false;
  if (!codec_.encode) return SettingsLocalSaveResult::codec_unavailable;
  const auto encoded = codec_.encode(codec_.context, state_.local);
  store_.write(SettingsPreferenceKey::local_record, encoded);
  return SettingsLocalSaveResult::completed;
}

}  // namespace florr::client::ui

#include "ui/settings_dropdown.hpp"
#include "ui/settings_preferences.hpp"

#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined(__cpp_exceptions)
#define SETTINGS_FIXTURE_THROW(message) throw std::runtime_error(message)
#else
#define SETTINGS_FIXTURE_THROW(message) __builtin_trap()
#endif

namespace {

using namespace florr::client::ui;

struct Fixture {
  bool storage_available{true};
  bool throw_read{};
  bool throw_write{};
  bool throw_remove{};
  bool throw_schedule{};
  bool throw_encode{};
  std::map<SettingsPreferenceKey, std::string> storage;
  std::vector<std::string> events;
  SettingsLocalPreferences decoded{158, -0.0f};
  SettingsLocalPreferences encoded{};
  SettingsRealmPreferences prepared{};
  SettingsPreferencesOwner* owner{};

  SettingsPreferenceStorageHost host() {
    return {
        this,
        [](void* user) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("available");
          return fixture.storage_available;
        },
        [](void* user, SettingsPreferenceKey key) -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("read");
          if (fixture.throw_read) SETTINGS_FIXTURE_THROW("read");
          const auto found = fixture.storage.find(key);
          if (found == fixture.storage.end() || found->second.empty())
            return std::nullopt;
          auto value = found->second;
          const auto terminator = value.find('\0');
          if (terminator != std::string::npos) value.resize(terminator);
          return value;
        },
        [](void* user, SettingsPreferenceKey key, std::string_view value) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("write");
          if (fixture.throw_write) SETTINGS_FIXTURE_THROW("write");
          fixture.storage[key] = value;
        },
        [](void* user, SettingsPreferenceKey key) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.emplace_back("remove");
          if (fixture.throw_remove) SETTINGS_FIXTURE_THROW("remove");
          fixture.storage.erase(key);
        }};
  }

  SettingsLocalRecordCodec codec() {
    return {
        this,
        [](void* user, std::string_view record) {
          auto& fixture = *static_cast<Fixture*>(user);
          assert(record == "complete-local-record");
          fixture.events.emplace_back("decode");
          return fixture.decoded;
        },
        [](void* user, const SettingsLocalPreferences& local) {
          auto& fixture = *static_cast<Fixture*>(user);
          assert(!fixture.owner->state().local_save_dirty);
          fixture.events.emplace_back("encode");
          fixture.encoded = local;
          if (fixture.throw_encode) SETTINGS_FIXTURE_THROW("encode");
          return std::string("complete-local-record");
        }};
  }

  SettingsPreferencesCallbacks callbacks() {
    return {
        this,
        [](void* user, std::uint32_t delay) {
          auto& fixture = *static_cast<Fixture*>(user);
          assert(delay == 0 && fixture.owner->state().local_save_dirty);
          fixture.events.emplace_back("schedule");
          if (fixture.throw_schedule) SETTINGS_FIXTURE_THROW("schedule");
        },
        [](void* user, const SettingsRealmPreferences& realm) {
          auto& fixture = *static_cast<Fixture*>(user);
          assert(realm.reconnect_requested);
          assert(realm.forced_server_override.empty());
          fixture.events.emplace_back("prepare");
          fixture.prepared = realm;
        }};
  }
};

template <typename Callback>
void throws(Callback callback, std::string_view expected) {
#if defined(__cpp_exceptions)
  try {
    callback();
    assert(false);
  } catch (const std::runtime_error& error) {
    assert(error.what() == expected);
  }
#else
  (void)callback;
  (void)expected;
#endif
}

void cache_and_host_failures() {
  Fixture fixture;
  SettingsPreferenceStore store(fixture.host());
  assert(!store.read(SettingsPreferenceKey::language));
  assert(!store.read(SettingsPreferenceKey::language));
  assert((fixture.events ==
          std::vector<std::string>{"available", "read", "read"}));
  fixture.events.clear();
  fixture.storage[SettingsPreferenceKey::language] = "";
  assert(!store.read(SettingsPreferenceKey::language));
  fixture.storage[SettingsPreferenceKey::language] = "en_US";
  assert(store.read(SettingsPreferenceKey::language) == "en_US");
  fixture.storage[SettingsPreferenceKey::language] = "external-change";
  assert(store.read(SettingsPreferenceKey::language) == "en_US");
  assert((fixture.events == std::vector<std::string>{"read", "read"}));

  fixture.events.clear();
  store.write(SettingsPreferenceKey::language, "en_US");
  assert(fixture.events.empty());
#if defined(__cpp_exceptions)
  fixture.throw_write = true;
  throws([&] { store.write(SettingsPreferenceKey::language, "zh_CN"); }, "write");
  assert(store.read(SettingsPreferenceKey::language) == "zh_CN");
  store.write(SettingsPreferenceKey::language, "zh_CN");
  assert((fixture.events == std::vector<std::string>{"write"}));
  fixture.throw_write = false;
  fixture.throw_remove = true;
  throws([&] { store.remove(SettingsPreferenceKey::language); }, "remove");
  assert(store.read(SettingsPreferenceKey::language) == "external-change");
  assert((fixture.events ==
          std::vector<std::string>{"write", "remove", "read"}));
#endif

  Fixture unavailable;
  unavailable.storage_available = false;
  SettingsPreferenceStore offline(unavailable.host());
  assert(!offline.read(SettingsPreferenceKey::realm));
  offline.write(SettingsPreferenceKey::realm, "");
  assert(offline.read(SettingsPreferenceKey::realm) == "");
  offline.remove(SettingsPreferenceKey::realm);
  assert(!offline.read(SettingsPreferenceKey::realm));
  assert((unavailable.events == std::vector<std::string>{"available"}));
}

void realm_order_and_matching_destination() {
  Fixture fixture;
  SettingsPreferenceStore store(fixture.host());
  SettingsPreferencesOwner owner(store, fixture.codec(), fixture.callbacks());
  fixture.owner = &owner;
  auto state = owner.state();
  state.realm.forced_server_override = "forced-server";
  owner.restore_state(state);
  assert(owner.select_realm(0, {""}) == SettingsRealmChange::unchanged);
  assert(fixture.events.empty());
#if defined(__cpp_exceptions)
  fixture.throw_write = true;
  throws([&] { owner.select_realm(1, {"vultr-miami"}); }, "write");
  assert(owner.state().realm.previous_selection == 1);
  assert(owner.state().realm.realm.empty());
  assert(owner.state().realm.forced_server_override == "forced-server");
  assert(!owner.state().realm.reconnect_requested);
  fixture.events.clear();
  assert(owner.select_realm(1, {"vultr-miami"}) ==
         SettingsRealmChange::unchanged);
  assert(fixture.events.empty());

  fixture.throw_write = false;
#endif
#if !defined(__cpp_exceptions)
  store.write(SettingsPreferenceKey::realm, "vultr-miami");
  fixture.events.clear();
#endif
  state = owner.state();
  state.realm.previous_selection = 0;
  state.realm.realm = "vultr-miami";
  owner.restore_state(state);
  assert(owner.select_realm(1, {"vultr-miami"}) ==
         SettingsRealmChange::preference_stored);
  assert(owner.state().realm.forced_server_override == "forced-server");
  assert(!owner.state().realm.reconnect_requested);
  assert(fixture.events.empty());
  assert(owner.select_realm(3, {"vultr-tokyo"}) ==
         SettingsRealmChange::reconnect_prepared);
  assert((fixture.events == std::vector<std::string>{"write", "prepare"}));
  assert(fixture.prepared.realm == "vultr-tokyo");
  assert(owner.state().realm.realm_nonempty);
  fixture.events.clear();
  owner.select_realm(0, {""});
  assert(!owner.state().realm.realm_nonempty);
  assert(fixture.storage.at(SettingsPreferenceKey::realm).empty());
  assert((fixture.events == std::vector<std::string>{"write", "prepare"}));
}

void quality_lifecycle_and_codec_dependency() {
  Fixture fixture;
  SettingsPreferenceStore store(fixture.host());
  SettingsPreferencesOwner owner(store, fixture.codec(), fixture.callbacks());
  fixture.owner = &owner;
  assert(owner.load_local_record() == SettingsLocalLoadResult::defaults);
  assert(owner.state().local.quality == 2);
  assert(owner.state().local.scale == 1.0f);
  fixture.events.clear();
  assert(!owner.select_quality(SettingsQuality::high));
  assert(owner.select_quality_index(256));
  assert(owner.select_quality(SettingsQuality::medium));
  assert(owner.select_quality_index(513) == false);
  assert((fixture.events == std::vector<std::string>{"schedule"}));
  assert(owner.save_local_record() == SettingsLocalSaveResult::completed);
  assert(!owner.state().local_save_dirty);
  assert(fixture.encoded.quality == 1 && fixture.encoded.scale == 1.0f);
  assert((fixture.events ==
          std::vector<std::string>{"schedule", "encode", "write"}));
  fixture.events.clear();
  owner.select_quality_index(std::numeric_limits<std::uint32_t>::max());
  assert(owner.state().local.quality == 255);
#if defined(__cpp_exceptions)
  fixture.throw_encode = true;
  throws([&] { owner.save_local_record(); }, "encode");
  assert(!owner.state().local_save_dirty);
  fixture.throw_encode = false;
  fixture.throw_schedule = true;
  throws([&] { owner.select_quality(SettingsQuality::low); }, "schedule");
  assert(owner.state().local.quality == 0 && owner.state().local_save_dirty);
  fixture.throw_schedule = false;
#endif

  Fixture saved;
  saved.storage[SettingsPreferenceKey::local_record] = "complete-local-record";
  SettingsPreferenceStore saved_store(saved.host());
  SettingsPreferencesOwner loaded(saved_store, saved.codec(), saved.callbacks());
  saved.owner = &loaded;
  assert(loaded.load_local_record() == SettingsLocalLoadResult::decoded);
  assert(loaded.state().local.quality == 158);
  assert(std::bit_cast<std::uint32_t>(loaded.state().local.scale) == 0x80000000);
  assert((saved.events ==
          std::vector<std::string>{"available", "read", "decode"}));

  Fixture incomplete;
  SettingsPreferenceStore incomplete_store(incomplete.host());
  SettingsPreferencesOwner unresolved(incomplete_store, {}, incomplete.callbacks());
  incomplete.owner = &unresolved;
  unresolved.select_quality(SettingsQuality::low);
  assert(unresolved.save_local_record() ==
         SettingsLocalSaveResult::codec_unavailable);
  assert(!unresolved.state().local_save_dirty);
  assert((incomplete.events == std::vector<std::string>{"schedule"}));
  incomplete.storage[SettingsPreferenceKey::local_record] = "unrecovered-record";
  assert(unresolved.load_local_record() ==
         SettingsLocalLoadResult::codec_unavailable);
  assert(unresolved.state().local.quality == 2);
}

void language_cache_and_failures() {
  Fixture fixture;
  SettingsPreferenceStore store(fixture.host());
  SettingsPreferencesOwner owner(store, fixture.codec(), fixture.callbacks());
  fixture.owner = &owner;
  assert(owner.select_language({"en_US"}));
  assert(!owner.select_language({"en_US"}));
  assert(owner.select_language({"zh_CN"}));
  assert(owner.select_language({""}));
  assert(!owner.select_language({""}));
  assert((fixture.events == std::vector<std::string>{
                                "available", "read", "write", "write",
                                "remove", "read"}));
#if defined(__cpp_exceptions)
  fixture.events.clear();
  fixture.throw_write = true;
  throws([&] { owner.select_language({"ja_JP"}); }, "write");
  assert(!owner.select_language({"ja_JP"}));
  assert((fixture.events == std::vector<std::string>{"read", "write"}));
#endif
  assert(owner.state().local.quality == 2);
  assert(!owner.state().local_save_dirty);
  assert(!owner.state().realm.reconnect_requested);
}

}  // namespace

int main() {
  cache_and_host_failures();
  realm_order_and_matching_destination();
  quality_lifecycle_and_codec_dependency();
  language_cache_and_failures();
}

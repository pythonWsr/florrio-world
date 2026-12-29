#include "core/json.hpp"
#include "ui/settings_dropdown.hpp"
#include "ui/settings_preferences.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using florr::core::JsonValue;
using florr::core::quote_json;
namespace ui = florr::client::ui;

struct DeclaredStorageFault : std::runtime_error {
  using std::runtime_error::runtime_error;
};

std::uint32_t unsigned_value(const JsonValue& value) {
  const auto number = value.as_integer();
  assert(number >= 0 && number <= 0xffffffffLL);
  return static_cast<std::uint32_t>(number);
}

std::string bool_json(bool value) { return value ? "true" : "false"; }

std::optional<ui::SettingsPreferenceKey> preference_key(std::string_view name) {
  for (const auto key :
       {ui::SettingsPreferenceKey::realm, ui::SettingsPreferenceKey::local_record,
        ui::SettingsPreferenceKey::language})
    if (ui::settings_preference_storage_name(key) == name) return key;
  return std::nullopt;
}

struct Fixture {
  std::map<ui::SettingsPreferenceKey, std::string> storage;
  std::map<unsigned, std::string> encoded_records;
  std::vector<std::string> events;
  std::set<std::uint32_t> timers;
  std::uint32_t next_timer{};
  std::string fault_operation;
  std::string fault_key;
  std::string active_language;
  std::array<std::uint32_t, 3> selected{};
  std::array<std::string, 3> connection;
  bool unavailable{};
  bool connection_deferred{};
  ui::SettingsPreferencesOwner* owner{};

  void storage_event(std::string_view operation, ui::SettingsPreferenceKey key,
                     std::optional<std::string_view> value = std::nullopt,
                     bool include_value = false) {
    const auto name = ui::settings_preference_storage_name(key);
    auto event = "{\"operation\":" + quote_json(operation) +
                 ",\"key\":" + quote_json(name);
    if (include_value)
      event += ",\"value\":" + (value ? quote_json(*value) : "null");
    events.push_back(event + "}");
    if (fault_operation == operation && fault_key == name)
      throw DeclaredStorageFault("Declared storage fault: " +
                                 std::string(operation) + " " +
                                 std::string(name));
  }

  ui::SettingsPreferenceStorageHost host() {
    return {
        this,
        [](void* user) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.events.push_back("{\"operation\":\"availability\",\"unavailable\":" +
                                   bool_json(fixture.unavailable) + "}");
          return !fixture.unavailable;
        },
        [](void* user, ui::SettingsPreferenceKey key) -> std::optional<std::string> {
          auto& fixture = *static_cast<Fixture*>(user);
          const auto found = fixture.storage.find(key);
          auto value =
              found == fixture.storage.end() || found->second.empty()
                  ? std::optional<std::string>{}
                  : std::optional<std::string>{found->second};
          fixture.storage_event("get", key, value, true);
          if (value) {
            const auto terminator = value->find('\0');
            if (terminator != std::string::npos) value->resize(terminator);
          }
          return value;
        },
        [](void* user, ui::SettingsPreferenceKey key, std::string_view value) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.storage_event("set", key, value, true);
          fixture.storage[key] = value;
        },
        [](void* user, ui::SettingsPreferenceKey key) {
          auto& fixture = *static_cast<Fixture*>(user);
          fixture.storage_event("delete", key);
          fixture.storage.erase(key);
        }};
  }

  ui::SettingsLocalRecordCodec codec() {
    return {this, nullptr,
            [](void* user, const ui::SettingsLocalPreferences& local) {
              auto& fixture = *static_cast<Fixture*>(user);
              assert(!fixture.owner->state().local_save_dirty);
              assert(local.scale == 1.0f);
              const auto found = fixture.encoded_records.find(local.quality);
              if (found == fixture.encoded_records.end())
                throw std::logic_error("Undeclared local record codec fixture");
              return found->second;
            }};
  }

  ui::SettingsPreferencesCallbacks callbacks() {
    return {
        this,
        [](void* user, std::uint32_t delay) {
          auto& fixture = *static_cast<Fixture*>(user);
          const auto id = fixture.next_timer++;
          fixture.events.push_back(
              "{\"operation\":\"schedule\",\"id\":" + std::to_string(id) +
              ",\"delay\":" + std::to_string(delay) + "}");
          fixture.timers.insert(id);
        },
        [](void* user, const ui::SettingsRealmPreferences& realm) {
          auto& fixture = *static_cast<Fixture*>(user);
          assert(realm.reconnect_requested);
          fixture.connection = {"", "", realm.realm};
        }};
  }
};

void write_strings(std::ostream& out, const std::vector<std::string>& strings,
                   std::size_t first = 0) {
  out << '[';
  for (auto index = first; index < strings.size(); ++index) {
    if (index != first) out << ',';
    out << strings[index];
  }
  out << ']';
}

void write_snapshot(std::ostream& out, const Fixture& fixture,
                    const ui::SettingsPreferencesOwner& owner) {
  const auto& state = owner.state();
  out << "{\"selected\":{\"realm\":" << fixture.selected[0]
      << ",\"quality\":" << fixture.selected[1]
      << ",\"language\":" << fixture.selected[2] << "}"
      << ",\"localQuality\":" << static_cast<unsigned>(state.local.quality)
      << ",\"qualityDirty\":" << bool_json(state.local_save_dirty)
      << ",\"qualityScaleBits\":"
      << std::bit_cast<std::uint32_t>(state.local.scale)
      << ",\"realmPrevious\":" << state.realm.previous_selection
      << ",\"realm\":" << quote_json(state.realm.realm)
      << ",\"realmOverride\":" << quote_json(state.realm.forced_server_override)
      << ",\"realmNonempty\":" << bool_json(state.realm.realm_nonempty)
      << ",\"discoveryRequested\":" << bool_json(state.realm.reconnect_requested)
      << ",\"connectionDeferred\":" << bool_json(fixture.connection_deferred)
      << ",\"connection\":{\"override\":" << quote_json(fixture.connection[0])
      << ",\"automatic\":" << quote_json(fixture.connection[1])
      << ",\"realm\":" << quote_json(fixture.connection[2]) << "}"
      << ",\"language\":" << quote_json(fixture.active_language)
      << ",\"pendingTimers\":[";
  bool first = true;
  for (const auto timer : fixture.timers) {
    if (!first) out << ',';
    first = false;
    out << timer;
  }
  out << "],\"storage\":{";
  first = true;
  for (const auto& [key, value] : fixture.storage) {
    if (!first) out << ',';
    first = false;
    out << quote_json(ui::settings_preference_storage_name(key)) << ':'
        << quote_json(value);
  }
  out << "}}";
}

void run(const JsonValue& configuration) {
  Fixture fixture;
  fixture.unavailable = configuration.at("unavailable").as_bool();
  for (const auto& [name, value] : configuration.at("storage").members()) {
    const auto key = preference_key(name);
    assert(key);
    fixture.storage[*key] = value.as_string();
  }
  for (const auto& item : configuration.at("codec").items())
    fixture.encoded_records[unsigned_value(item.at("quality"))] =
        item.at("record").as_string();
  const auto& initial = configuration.at("initial");
  fixture.active_language = initial.at("language").as_string();
  fixture.connection_deferred = initial.at("connectionDeferred").as_bool();
  fixture.connection = {initial.at("connection").at("override").as_string(),
                        initial.at("connection").at("automatic").as_string(),
                        initial.at("connection").at("realm").as_string()};
  fixture.selected = {unsigned_value(initial.at("selected").at("realm")),
                      unsigned_value(initial.at("selected").at("quality")),
                      unsigned_value(initial.at("selected").at("language"))};
  ui::SettingsPreferencesState state;
  state.local.quality =
      static_cast<std::uint8_t>(unsigned_value(initial.at("localQuality")));
  state.local.scale = std::bit_cast<float>(
      unsigned_value(initial.at("qualityScaleBits")));
  state.local_save_dirty = initial.at("qualityDirty").as_bool();
  state.realm.previous_selection = unsigned_value(initial.at("realmPrevious"));
  state.realm.realm = initial.at("realm").as_string();
  state.realm.forced_server_override = initial.at("realmOverride").as_string();
  state.realm.realm_nonempty = initial.at("realmNonempty").as_bool();
  state.realm.reconnect_requested = initial.at("discoveryRequested").as_bool();

  ui::SettingsPreferenceStore store(fixture.host());
  ui::SettingsPreferencesOwner owner(store, fixture.codec(), fixture.callbacks());
  fixture.owner = &owner;
  owner.restore_state(std::move(state));
  for (const auto key :
       {ui::SettingsPreferenceKey::local_record,
        ui::SettingsPreferenceKey::language, ui::SettingsPreferenceKey::realm})
    (void)store.read(key);
  fixture.events.clear();
  if (const auto* fault = configuration.find("fault"); fault && !fault->is_null()) {
    fixture.fault_operation = fault->at("operation").as_string();
    fixture.fault_key = fault->at("key").as_string();
  }

  std::cout << '[';
  bool first = true;
  for (const auto& action : configuration.at("actions").items()) {
    if (!first) std::cout << ',';
    first = false;
    const auto kind = action.at("kind").as_string();
    const auto event_begin = fixture.events.size();
    std::string error{"null"};
    try {
      if (kind == "realm") {
        fixture.selected[0] = unsigned_value(action.at("selected"));
        owner.select_realm(fixture.selected[0], {action.at("value").as_string()});
      } else if (kind == "quality") {
        fixture.selected[1] = unsigned_value(action.at("selected"));
        owner.select_quality_index(fixture.selected[1]);
      } else if (kind == "language") {
        fixture.selected[2] = unsigned_value(action.at("selected"));
        owner.select_language({action.at("value").as_string()});
      } else {
        assert(kind == "save");
        const auto id = unsigned_value(action.at("id"));
        assert(fixture.timers.erase(id) == 1);
        owner.save_local_record();
      }
    } catch (const DeclaredStorageFault& failure) {
      error = "{\"name\":\"Error\",\"message\":" +
              quote_json(failure.what()) + "}";
    }
    std::cout << "{\"error\":" << error << ",\"events\":";
    write_strings(std::cout, fixture.events, event_begin);
    std::cout << ",\"after\":";
    write_snapshot(std::cout, fixture, owner);
    std::cout << '}';
  }
  std::cout << "]\n";
}

}  // namespace

int main() {
  std::string line;
  while (std::getline(std::cin, line))
    run(florr::core::parse_json(line));
}

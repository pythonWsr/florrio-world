#pragma once

#include "core/local_storage.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace florr::client::ui {

enum class SettingsQuality : std::uint8_t;
struct SettingsRealmChoice;
struct SettingsLanguageChoice;

enum class SettingsPreferenceKey : std::uint8_t {
  realm,
  local_record,
  language,
};

std::string_view settings_preference_storage_name(
    SettingsPreferenceKey key) noexcept;

struct SettingsPreferenceStorageHost {
  void* context{};
  bool (*available)(void*){};
  // nullopt means absent. A present empty string remains a cacheable value.
  std::optional<std::string> (*read)(void*, SettingsPreferenceKey){};
  void (*write)(void*, SettingsPreferenceKey, std::string_view){};
  void (*remove)(void*, SettingsPreferenceKey){};
};

// Cache mutations precede host writes and removals, including when they throw.
class SettingsPreferenceStore {
 public:
  explicit SettingsPreferenceStore(SettingsPreferenceStorageHost host);
  explicit SettingsPreferenceStore(core::LocalStorage& storage) noexcept;
  SettingsPreferenceStore(const SettingsPreferenceStore&) = delete;
  SettingsPreferenceStore& operator=(const SettingsPreferenceStore&) = delete;
  SettingsPreferenceStore(SettingsPreferenceStore&&) = delete;
  SettingsPreferenceStore& operator=(SettingsPreferenceStore&&) = delete;

  std::optional<std::string> read(SettingsPreferenceKey key);
  void write(SettingsPreferenceKey key, std::string_view value);
  void remove(SettingsPreferenceKey key);

 private:
  SettingsPreferenceStorageHost host_{};
  std::optional<core::LocalStorage> owned_storage_;
  core::LocalStorage* storage_{};
};

struct SettingsLocalPreferences {
  std::uint8_t quality{2};
  float scale{1.0f};
};

// The codec owns the complete record, including recovered favorites data.
// Neither callback may substitute a quality-only florrio_settings record.
struct SettingsLocalRecordCodec {
  void* context{};
  SettingsLocalPreferences (*decode)(void*, std::string_view){};
  std::string (*encode)(void*, const SettingsLocalPreferences&){};
};

struct SettingsRealmPreferences {
  std::uint32_t previous_selection{};
  std::string realm;
  std::string forced_server_override;
  bool realm_nonempty{};
  bool reconnect_requested{};
};

struct SettingsPreferencesState {
  SettingsLocalPreferences local{};
  SettingsRealmPreferences realm{};
  bool local_save_dirty{};
};

struct SettingsPreferencesCallbacks {
  void* context{};
  // The scheduler must deliver save_local_record in a later event turn.
  void (*schedule_local_save)(void*, std::uint32_t delay_ms){};
  // This prepares the next connection owner; it must not open a socket here.
  void (*prepare_realm_connection)(void*, const SettingsRealmPreferences&){};
};

enum class SettingsRealmChange : std::uint8_t {
  unchanged,
  preference_stored,
  reconnect_prepared,
};

enum class SettingsLocalLoadResult : std::uint8_t {
  defaults,
  decoded,
  codec_unavailable,
};

enum class SettingsLocalSaveResult : std::uint8_t {
  completed,
  codec_unavailable,
};

class SettingsPreferencesOwner {
 public:
  SettingsPreferencesOwner(SettingsPreferenceStore& store,
                           SettingsLocalRecordCodec codec,
                           SettingsPreferencesCallbacks callbacks);

  const SettingsPreferencesState& state() const noexcept { return state_; }
  void restore_state(SettingsPreferencesState state);
  SettingsLocalLoadResult load_local_record();

  SettingsRealmChange select_realm(std::uint32_t selected,
                                  const SettingsRealmChoice& choice);
  bool select_quality(SettingsQuality quality);
  bool select_quality_index(std::uint32_t selected);
  bool select_language(const SettingsLanguageChoice& choice);

  // Deliver exactly the callback previously accepted by the host scheduler.
  SettingsLocalSaveResult save_local_record();

 private:
  SettingsPreferenceStore& store_;
  SettingsLocalRecordCodec codec_;
  SettingsPreferencesCallbacks callbacks_;
  SettingsPreferencesState state_{};
};

}  // namespace florr::client::ui

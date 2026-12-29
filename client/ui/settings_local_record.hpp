#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "settings_preferences.hpp"

namespace florr::client::ui {

// Keeps the complete local record alive while scalar preferences change.
class SettingsLocalRecordOwner {
 public:
  SettingsLocalRecordOwner();
  ~SettingsLocalRecordOwner();
  SettingsLocalRecordOwner(const SettingsLocalRecordOwner&) = delete;
  SettingsLocalRecordOwner& operator=(const SettingsLocalRecordOwner&) = delete;

  // Starts a fresh record lifetime, not a runtime storage-reload operation.
  void reset_defaults();
  SettingsLocalPreferences decode(std::string_view encoded);
  std::string encode(const SettingsLocalPreferences& preferences) const;
  SettingsLocalRecordCodec codec() noexcept;

  std::size_t favorite_count() const noexcept;
  bool contains_favorite(std::string_view value) const;
  std::vector<std::string> favorite_values() const;

 private:
  struct Favorites;
  std::unique_ptr<Favorites> favorites_;
};

}  // namespace florr::client::ui

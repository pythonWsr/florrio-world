#pragma once

#include "core/local_storage.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::core {

struct ChangelogRevisionSource {
  void* context{};
  std::string (*read)(void*){};
};

// One homepage lifetime borrows the shared storage owner. Locale and revision
// belong to the already-selected immutable changelog, not the browser locale.
class ChangelogReadState {
 public:
  ChangelogReadState(LocalStorage& storage, std::string_view locale,
                     std::string_view revision);
  ChangelogReadState(LocalStorage& storage, std::string_view locale,
                     ChangelogRevisionSource revision);

  bool attention();
  void mark_read();
  bool acknowledged() const noexcept { return acknowledged_; }

 private:
  std::string_view revision();

  LocalStorage& storage_;
  std::string locale_;
  ChangelogRevisionSource revision_source_{};
  std::optional<std::string> revision_;
  bool acknowledged_{};
};

}  // namespace florr::client::core

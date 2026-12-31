#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace florr::client::core {

struct LocalStorageHost {
  void* context{};
  bool (*available)(void*){};
  // The browser's empty stored value is absent; a nonempty value beginning
  // with NUL still becomes a present, empty native string.
  std::optional<std::string> (*read)(void*, std::string_view key){};
  void (*write)(void*, std::string_view key, std::string_view value){};
  void (*remove)(void*, std::string_view key){};
};

// One native owner shares availability and successful reads across all keys.
// Missing reads are not cached; mutations precede potentially throwing effects.
class LocalStorage {
 public:
  explicit LocalStorage(LocalStorageHost host);
  LocalStorage(const LocalStorage&) = delete;
  LocalStorage& operator=(const LocalStorage&) = delete;
  LocalStorage(LocalStorage&&) = delete;
  LocalStorage& operator=(LocalStorage&&) = delete;

  std::optional<std::string> read(std::string_view key);
  void write(std::string_view key, std::string_view value);
  void remove(std::string_view key);

 private:
  struct KeyHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view key) const noexcept {
      return std::hash<std::string_view>{}(key);
    }
  };

  bool available();

  LocalStorageHost host_;
  std::optional<bool> available_;
  std::unordered_map<std::string, std::string, KeyHash, std::equal_to<>> cache_;
};

}  // namespace florr::client::core

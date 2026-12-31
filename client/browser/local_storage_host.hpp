#pragma once

#include "core/local_storage.hpp"

#include <emscripten/val.h>

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::browser {

class LocalStorageHost {
 public:
  LocalStorageHost() = default;
  LocalStorageHost(const LocalStorageHost&) = delete;
  LocalStorageHost& operator=(const LocalStorageHost&) = delete;
  LocalStorageHost(LocalStorageHost&&) = delete;
  LocalStorageHost& operator=(LocalStorageHost&&) = delete;

  bool set(emscripten::val available, emscripten::val read,
           emscripten::val write, emscripten::val remove);
  void clear() noexcept;
  bool ready() const noexcept { return !available_.isUndefined(); }
  core::LocalStorageHost host() noexcept;

  bool available();
  std::optional<std::string> read(std::string_view key);
  void write(std::string_view key, std::string_view value);
  void remove(std::string_view key);

 private:
  emscripten::val available_{emscripten::val::undefined()};
  emscripten::val read_{emscripten::val::undefined()};
  emscripten::val write_{emscripten::val::undefined()};
  emscripten::val remove_{emscripten::val::undefined()};
};

}  // namespace florr::client::browser

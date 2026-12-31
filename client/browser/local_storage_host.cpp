#include "browser/local_storage_host.hpp"

#include <utility>

namespace florr::client::browser {

bool LocalStorageHost::set(emscripten::val available, emscripten::val read,
                           emscripten::val write, emscripten::val remove) {
  if (ready()) return false;
  for (const auto* callback : {&available, &read, &write, &remove}) {
    if (callback->typeOf().as<std::string>() != "function") return false;
  }
  available_ = std::move(available);
  read_ = std::move(read);
  write_ = std::move(write);
  remove_ = std::move(remove);
  return true;
}

void LocalStorageHost::clear() noexcept {
  available_ = emscripten::val::undefined();
  read_ = emscripten::val::undefined();
  write_ = emscripten::val::undefined();
  remove_ = emscripten::val::undefined();
}

core::LocalStorageHost LocalStorageHost::host() noexcept {
  return {
      this,
      [](void* context) {
        return static_cast<LocalStorageHost*>(context)->available();
      },
      [](void* context, std::string_view key) {
        return static_cast<LocalStorageHost*>(context)->read(key);
      },
      [](void* context, std::string_view key, std::string_view value) {
        static_cast<LocalStorageHost*>(context)->write(key, value);
      },
      [](void* context, std::string_view key) {
        static_cast<LocalStorageHost*>(context)->remove(key);
      }};
}

bool LocalStorageHost::available() {
  if (!ready()) __builtin_trap();
  return available_().as<bool>();
}

std::optional<std::string> LocalStorageHost::read(std::string_view key) {
  const auto value = read_(std::string(key));
  if (value.typeOf().as<std::string>() != "string") return std::nullopt;
  auto text = value.as<std::string>();
  const auto terminator = text.find('\0');
  if (terminator != std::string::npos) text.resize(terminator);
  return text;
}

void LocalStorageHost::write(std::string_view key, std::string_view value) {
  write_(std::string(key), std::string(value));
}

void LocalStorageHost::remove(std::string_view key) {
  remove_(std::string(key));
}

}  // namespace florr::client::browser

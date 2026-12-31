#include "core/local_storage.hpp"

namespace florr::client::core {
namespace {

std::string_view cstring_prefix(std::string_view value) noexcept {
  return value.substr(0, value.find('\0'));
}

}  // namespace

LocalStorage::LocalStorage(LocalStorageHost host) : host_(host) {
  if (!host_.available || !host_.read || !host_.write || !host_.remove)
    __builtin_trap();
}

bool LocalStorage::available() {
  if (!available_) available_ = host_.available(host_.context);
  return *available_;
}

std::optional<std::string> LocalStorage::read(std::string_view key) {
  key = cstring_prefix(key);
  const auto found = cache_.find(key);
  if (found != cache_.end()) return found->second;
  if (!available()) return std::nullopt;
  auto value = host_.read(host_.context, key);
  if (value) {
    value->resize(cstring_prefix(*value).size());
    cache_.emplace(key, *value);
  }
  return value;
}

void LocalStorage::write(std::string_view key, std::string_view value) {
  key = cstring_prefix(key);
  value = cstring_prefix(value);
  const auto found = cache_.find(key);
  if (found != cache_.end() && found->second == value) return;
  const auto [entry, inserted] = cache_.insert_or_assign(std::string(key),
                                                       std::string(value));
  (void)inserted;
  if (available()) host_.write(host_.context, entry->first, entry->second);
}

void LocalStorage::remove(std::string_view key) {
  key = cstring_prefix(key);
  const auto found = cache_.find(key);
  if (found != cache_.end()) cache_.erase(found);
  if (available()) host_.remove(host_.context, key);
}

}  // namespace florr::client::core

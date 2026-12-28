#include "core/string_registry.hpp"
#include "core/localization_data.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {

florr::client::core::StringRegistry registry;
florr::client::core::StringLookupResult last_lookup;
std::uint32_t initialize_calls{};
std::uint32_t missing_calls{};
std::string last_missing;

std::string_view key_view(const char* key, std::uint32_t length) noexcept {
  if (length == 0) return {};
  if (key == nullptr) __builtin_trap();
  return {key, length};
}

void initialize_registry(void*) noexcept {
  ++initialize_calls;
  registry.initialize_resources(florr::client::core::resources());
}

void report_missing(void*, std::string_view key) noexcept {
  ++missing_calls;
  if (key.empty()) {
    last_missing.clear();
  } else {
    last_missing.assign(key.data(), key.size());
  }
}

const florr::client::core::StringRegistryHooks hooks{
    nullptr, initialize_registry, report_missing};

}  // namespace

extern "C" {

CLIENT_EXPORT("string_registry_reset") void string_registry_reset() {
  registry.reset();
  last_lookup = {};
  initialize_calls = 0;
  missing_calls = 0;
  last_missing.clear();
}

CLIENT_EXPORT("string_registry_reserve") void string_registry_reserve(
    std::uint32_t capacity) {
  registry.reserve(capacity);
}

CLIENT_EXPORT("string_registry_set") void string_registry_set(
    const char* key, std::uint32_t length, std::uint32_t value) {
  registry.set(key_view(key, length), value);
}

CLIENT_EXPORT("string_registry_erase") std::uint32_t string_registry_erase(
    const char* key, std::uint32_t length) {
  return registry.erase(key_view(key, length)) ? 1u : 0u;
}

CLIENT_EXPORT("string_registry_initialize_embedded") void
string_registry_initialize_embedded() {
  if (!registry.initialized()) initialize_registry(nullptr);
}

// The result is returned through two typed accessors so callers never need to
// know the C++ bool layout or rely on an object offset in linear memory.
CLIENT_EXPORT("string_registry_lookup") std::uint32_t string_registry_lookup(
    const char* key, std::uint32_t length) {
  last_lookup = registry.lookup(key_view(key, length), hooks);
  return last_lookup.found ? 1u : 0u;
}

CLIENT_EXPORT("string_registry_lookup_value") std::uint32_t
string_registry_lookup_value() {
  return last_lookup.value;
}

CLIENT_EXPORT("string_registry_translate") std::uint32_t
string_registry_translate(const char* key, std::uint32_t length) {
  return registry.translation(key_view(key, length), hooks);
}

CLIENT_EXPORT("string_registry_size") std::uint32_t string_registry_size() {
  return static_cast<std::uint32_t>(registry.size());
}

CLIENT_EXPORT("string_registry_initialized") std::uint32_t
string_registry_initialized() {
  return registry.initialized() ? 1u : 0u;
}

CLIENT_EXPORT("string_registry_initialize_count") std::uint32_t
string_registry_initialize_count() {
  return initialize_calls;
}

CLIENT_EXPORT("string_registry_missing_count") std::uint32_t
string_registry_missing_count() {
  return missing_calls;
}

CLIENT_EXPORT("string_registry_missing_copy") std::uint32_t
string_registry_missing_copy(char* destination, std::uint32_t capacity) {
  if (destination == nullptr || capacity < last_missing.size()) return 0;
  if (!last_missing.empty()) {
    std::memcpy(destination, last_missing.data(), last_missing.size());
  }
  return static_cast<std::uint32_t>(last_missing.size());
}

CLIENT_EXPORT("string_registry_key_copy") std::uint32_t string_registry_key_copy(
    std::uint32_t index, char* destination, std::uint32_t capacity) {
  const auto value = registry.key_at(index);
  if (destination == nullptr || capacity < value.size()) return 0;
  if (!value.empty()) std::memcpy(destination, value.data(), value.size());
  return static_cast<std::uint32_t>(value.size());
}

CLIENT_EXPORT("string_registry_locale_name_copy") std::uint32_t
string_registry_locale_name_copy(const char* locale, std::uint32_t length,
                                 char* destination, std::uint32_t capacity) {
  const auto value = registry.locale_name(key_view(locale, length));
  if (destination == nullptr || capacity < value.size()) return 0;
  if (!value.empty()) std::memcpy(destination, value.data(), value.size());
  return static_cast<std::uint32_t>(value.size());
}

}  // extern "C"

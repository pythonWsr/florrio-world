#pragma once

#include "core/localization_data.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace florr::client::core {

struct StringKeyHash {
  using is_transparent = void;

  std::size_t operator()(std::string_view key) const noexcept {
    std::uint32_t hash = 2166136261u;
    for (const auto byte : key) {
      hash ^= static_cast<unsigned char>(byte);
      hash *= 16777619u;
    }
    return static_cast<std::size_t>(hash);
  }

  std::size_t operator()(const std::string& key) const noexcept {
    return (*this)(std::string_view(key));
  }
};

struct StringKeyEqual {
  using is_transparent = void;

  bool operator()(std::string_view left, std::string_view right) const noexcept {
    return left == right;
  }
};

// The registry stores localization/content keys as owned byte strings. Keys
// are not required to be NUL terminated: callers provide an explicit length,
// which keeps UTF-8 and binary fixtures safe.
struct StringLookupResult {
  std::uint32_t value{};
  bool found{};
};

// f902 is the lazy initializer called before the first lookup. Missing-key
// reporting is kept as a callback because the formatter belongs to the wider
// client runtime, not to the registry itself.
struct StringRegistryHooks {
  void* context{};
  void (*initialize)(void* context) noexcept{};
  void (*report_missing)(void* context,
                         std::string_view key) noexcept{};
};

class StringRegistry {
 public:
  StringRegistry() = default;

  void reset() noexcept;
  void reserve(std::size_t capacity);
  void set(std::string_view key, std::uint32_t value);
  bool erase(std::string_view key) noexcept;
  void initialize_resources(std::span<const LocaleResource> resources);

  StringLookupResult lookup(
      std::string_view key, const StringRegistryHooks& hooks = {}) noexcept;
  std::uint32_t translation(
      std::string_view key, const StringRegistryHooks& hooks = {}) noexcept;
  [[nodiscard]] std::string_view key_at(std::size_t index) const noexcept;
  [[nodiscard]] std::string_view locale_name(
      std::string_view locale) const noexcept;

  bool initialized() const noexcept { return initialized_; }
  std::size_t size() const noexcept { return values_.size(); }

 private:
  void ensure_initialized(const StringRegistryHooks& hooks) noexcept;

  std::unordered_map<std::string, std::uint32_t, StringKeyHash, StringKeyEqual>
      values_;
  std::vector<std::string> keys_;
  std::unordered_map<std::string, std::string, StringKeyHash, StringKeyEqual>
      locale_names_;
  bool initialized_{};
};

}  // namespace florr::client::core

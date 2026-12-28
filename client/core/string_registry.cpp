#include "core/string_registry.hpp"

#include <array>

namespace florr::client::core {
namespace {

constexpr std::array<std::string_view, 7> kLocales{
    "en_US", "ja_JP", "pt_BR", "ru_RU", "vi_VN", "zh_CN", "zh_TW"};

struct LocaleAlias {
  std::string_view alias;
  std::string_view canonical;
};

constexpr std::array<LocaleAlias, 5> kLocaleAliases{{
    {"en", "en_US"},
    {"vn", "vi_VN"},
    {"pt", "pt_BR"},
    {"ja", "ja_JP"},
    {"ru", "ru_RU"},
}};

std::string_view canonical_locale(std::string_view locale) noexcept {
  for (const auto& alias : kLocaleAliases) {
    if (alias.alias == locale) return alias.canonical;
  }
  return locale;
}

bool registry_space(char value) noexcept {
  return value == '\t' || value == '\n' || value == '\f' ||
         value == '\r' || value == ' ';
}

std::string_view trim_registry_line(std::string_view line) noexcept {
  while (!line.empty() && registry_space(line.front())) line.remove_prefix(1);
  while (!line.empty() && registry_space(line.back())) line.remove_suffix(1);
  return line;
}

bool text_file(std::string_view name) noexcept {
  return name.size() >= 4 && name.ends_with(".txt") &&
         name != "changelog.txt";
}

}  // namespace

void StringRegistry::reset() noexcept {
  values_.clear();
  keys_.clear();
  locale_names_.clear();
  initialized_ = false;
}

void StringRegistry::reserve(std::size_t capacity) {
  values_.reserve(capacity);
}

void StringRegistry::set(std::string_view key, std::uint32_t value) {
  values_[std::string(key)] = value;
}

bool StringRegistry::erase(std::string_view key) noexcept {
  const auto found = values_.find(key);
  if (found == values_.end()) return false;
  values_.erase(found);
  return true;
}

void StringRegistry::initialize_resources(
    std::span<const LocaleResource> resources) {
  if (initialized_) return;
  values_.clear();
  keys_.clear();
  locale_names_.clear();
  values_.reserve(4135);
  keys_.reserve(4135);
  values_.emplace(std::string{}, 0);
  keys_.emplace_back();

  const auto intern_text = [this](std::string_view text,
                                  std::string_view locale) {
    while (!text.empty()) {
      const auto end = text.find('\n');
      auto line = text.substr(0, end);
      if (end == std::string_view::npos) text = {};
      else text.remove_prefix(end + 1);
      while (!line.empty() && line.back() == '\r') line.remove_suffix(1);
      const auto nonblank = trim_registry_line(line);
      if (nonblank.empty() || nonblank.front() == '#') continue;
      const auto separator = line.find('=');
      if (separator == std::string_view::npos || separator == 0) continue;
      const auto key = trim_registry_line(line.substr(0, separator));
      if (key.empty()) continue;
      if (values_.find(key) != values_.end()) {
        if (key == "UI/Language/Name" && !locale.empty()) {
          locale_names_[std::string(locale)] =
              std::string(line.substr(separator + 1));
        }
        continue;
      }
      const auto id = static_cast<std::uint32_t>(keys_.size());
      values_.emplace(std::string(key), id);
      keys_.emplace_back(key);
      if (key == "UI/Language/Name" && !locale.empty()) {
        locale_names_[std::string(locale)] =
            std::string(line.substr(separator + 1));
      }
    }
  };

  const LocaleResource* base = nullptr;
  for (const auto& resource : resources) {
    if (resource.locale.empty() && resource.name == "base.txt") {
      base = &resource;
      break;
    }
  }
  if (base == nullptr) __builtin_trap();
  intern_text(base->text, {});

  for (const auto locale : kLocales) {
    for (const auto& resource : resources) {
      if (resource.locale == locale && text_file(resource.name)) {
        intern_text(resource.text, locale);
      }
    }
  }
  initialized_ = true;
}

void StringRegistry::ensure_initialized(
    const StringRegistryHooks& hooks) noexcept {
  if (initialized_) return;
  if (hooks.initialize != nullptr) hooks.initialize(hooks.context);
  initialized_ = true;
}

StringLookupResult StringRegistry::lookup(
    std::string_view key, const StringRegistryHooks& hooks) noexcept {
  ensure_initialized(hooks);
  const auto found = values_.find(key);
  if (found == values_.end()) return {};
  return {found->second, true};
}

std::uint32_t StringRegistry::translation(
    std::string_view key, const StringRegistryHooks& hooks) noexcept {
  const auto result = lookup(key, hooks);
  if (result.found) return result.value;
  if (hooks.report_missing != nullptr) {
    hooks.report_missing(hooks.context, key);
  }
  return 0;
}

std::string_view StringRegistry::key_at(std::size_t index) const noexcept {
  return index < keys_.size() ? std::string_view(keys_[index])
                              : std::string_view{};
}

std::string_view StringRegistry::locale_name(
    std::string_view locale) const noexcept {
  locale = canonical_locale(locale);
  const auto found = locale_names_.find(locale);
  return found == locale_names_.end() ? std::string_view{}
                                      : std::string_view(found->second);
}

}  // namespace florr::client::core

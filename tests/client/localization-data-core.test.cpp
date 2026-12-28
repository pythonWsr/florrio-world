#include "core/localization_data.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <string_view>

using florr::client::core::LocaleResource;
using florr::client::core::resources;

namespace {

constexpr std::array<std::string_view, 7> locales{
    "en_US", "ja_JP", "pt_BR", "ru_RU", "vi_VN", "zh_CN", "zh_TW"};
constexpr std::array<std::string_view, 14> names{
    "achievements.txt", "attributes.txt", "changelog.txt", "chat.txt",
    "commands.txt", "drops.txt", "format.txt", "maps.txt", "mobs.txt",
    "petals.txt", "rarities.txt", "talents.txt", "tutorial.txt", "ui.txt"};

void verify_base(const LocaleResource& resource) {
  assert(resource.locale.empty());
  assert(resource.name == "base.txt");
  assert(resource.text.size() == 512);
  assert(resource.text.starts_with("Colors/common=#7EEF6D\n"));
  assert(resource.text.ends_with("Colors/psionic=#c7a138\nColors/undead=#83b05d\n"));
}

void verify_locale(std::string_view locale, std::span<const LocaleResource> all) {
  std::size_t found{};
  for (const auto& resource : all) {
    if (resource.locale != locale) continue;
    assert(found < names.size());
    assert(resource.name == names[found]);
    assert(!resource.text.empty());
    ++found;
  }
  assert(found == names.size());
}

}  // namespace

int main() {
  const auto all = resources();
  assert(all.size() == 99);
  std::size_t bytes{};
  for (const auto& resource : all) bytes += resource.text.size();
  assert(bytes == 1'107'434);
  assert(!all.empty());
  verify_base(all.front());
  for (const auto locale : locales) verify_locale(locale, all);
  assert(all.back().locale == "zh_TW");
  assert(all.back().name == "ui.txt");
  assert(all.back().text.find("UI/") != std::string_view::npos);
}

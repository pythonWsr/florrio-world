#include "core/changelog_source.hpp"

#include <cassert>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace core = florr::client::core;

namespace {

struct Host {
  bool available{true};
  bool fail_remove{};
  std::map<std::string, std::string, std::less<>> values;
  std::vector<std::string> effects;

  core::LocalStorageHost callbacks() {
    return {
        this,
        [](void* user) {
          auto& host = *static_cast<Host*>(user);
          host.effects.emplace_back("available");
          return host.available;
        },
        [](void* user, std::string_view key) -> std::optional<std::string> {
          auto& host = *static_cast<Host*>(user);
          host.effects.emplace_back("read");
          const auto found = host.values.find(key);
          if (found == host.values.end()) return std::nullopt;
          return found->second;
        },
        [](void*, std::string_view, std::string_view) {},
        [](void* user, std::string_view key) {
          auto& host = *static_cast<Host*>(user);
          host.effects.emplace_back("remove");
#if defined(__cpp_exceptions)
          if (host.fail_remove) throw std::runtime_error("remove");
#endif
          host.values.erase(std::string(key));
        }};
  }
};

void retained_source_and_views() {
  Host host;
  host.values["florrio_custom_changelog"] = "Custom\n\tRetained body\n";
  core::LocalStorage storage(host.callbacks());
  core::ChangelogSource source(storage, "en_US");
  assert(!source.initialized());
  assert(host.effects.empty());
  const auto& document = source.document();
  assert(source.initialized());
  assert(document.entries.size() == 1);
  assert(document.entries.front().date == "Custom");
  assert(document.entries.front().lines.front().text == "Retained body");
  assert(!host.values.contains("florrio_custom_changelog"));
  host.values["florrio_custom_changelog"] = std::string(100000, 'x');
  assert(&source.document() == &document);
  assert(document.entries.front().date == "Custom");
  assert((host.effects == std::vector<std::string>{"available", "read", "remove"}));
}

void fallback_empty_and_unavailable() {
  Host unavailable;
  unavailable.available = false;
  unavailable.values["florrio_custom_changelog"] = "";
  core::LocalStorage unavailable_storage(unavailable.callbacks());
  core::ChangelogSource unavailable_source(unavailable_storage, "ja_JP");
  const auto& fallback = unavailable_source.document();
  const auto expected = core::parse_changelog(core::changelog_resource("ja_JP"));
  assert(fallback.entries.size() == expected.entries.size());
  assert(fallback.entries.front().date == expected.entries.front().date);
  assert(unavailable.effects.back() == "available");

  Host empty;
  empty.values["florrio_custom_changelog"] = "";
  core::LocalStorage empty_storage(empty.callbacks());
  core::ChangelogSource empty_source(empty_storage, "ja_JP");
  assert(empty_source.document().entries.empty());
  assert(empty.effects.back() == "remove");

  Host host;
  host.values["florrio_custom_changelog"] = std::string("\0ignored", 8);
  core::LocalStorage storage(host.callbacks());
  core::ChangelogSource source(storage, "en_US");
  assert(source.document().entries.empty());
  assert(!host.values.contains("florrio_custom_changelog"));
}

void failed_removal_does_not_publish_document() {
#if defined(__cpp_exceptions)
  Host host;
  host.values["florrio_custom_changelog"] = "Custom\n\tBody\n";
  core::LocalStorage storage(host.callbacks());
  core::ChangelogSource source(storage, "en_US");
  host.fail_remove = true;
  try {
    (void)source.document();
    assert(false);
  } catch (const std::runtime_error&) {
    assert(!source.initialized());
  }
  // Removal invalidated the shared cache before calling the host. Retrying
  // reads again and copies the replacement before publishing any views.
  host.fail_remove = false;
  host.values["florrio_custom_changelog"] = "Replacement\n\tNew body\n";
  assert(source.document().entries.front().date == "Replacement");
  assert((host.effects ==
          std::vector<std::string>{"available", "read", "remove", "read", "remove"}));
#endif
}

}  // namespace

int main() {
  retained_source_and_views();
  fallback_empty_and_unavailable();
  failed_removal_does_not_publish_document();
}

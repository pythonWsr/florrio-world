#include "browser/changelog_revision.hpp"

#include <functional>
#include <string_view>

namespace florr::client::browser {

std::string changelog_revision(const core::ChangelogEntry& entry) {
  static_assert(sizeof(std::size_t) == 4,
                "Changelog storage requires the pinned wasm32 libc++ hash");
  const std::hash<std::string_view> hash;
  const auto decimal_hash = [&hash](std::string_view text) {
    return std::to_string(hash(text)) + '\n';
  };
  std::string combined = decimal_hash(entry.date);
  for (const auto& line : entry.lines) combined += decimal_hash(line.text);
  return std::to_string(hash(combined));
}

std::string changelog_revision(const core::ChangelogDocument& document) {
  if (!document.entries.empty())
    return changelog_revision(document.entries.front());
  return changelog_revision(core::ChangelogEntry{});
}

}  // namespace florr::client::browser

#include "core/changelog.hpp"

#include "core/localization_data.hpp"

#include <utility>

namespace florr::client::core {
std::string_view changelog_resource(std::string_view locale) noexcept {
  constexpr std::string_view fallback = "en_US";
  std::string_view result;
  for (const auto& resource : resources()) {
    if (resource.name != "changelog.txt") continue;
    if (resource.locale == locale) return resource.text;
    if (resource.locale == fallback) result = resource.text;
  }
  return result;
}

ChangelogDocument parse_changelog(std::string_view source) {
  ChangelogDocument result;
  ChangelogEntry pending;
  while (!source.empty()) {
    const auto end = source.find('\n');
    auto line = source.substr(0, end);
    if (end == std::string_view::npos) source = {};
    else source.remove_prefix(end + 1);
    if (line.empty()) {
      ++result.ignored_blank_lines;
      continue;
    }
    if (line.front() == '#') {
      ++result.ignored_comments;
      continue;
    }
    if (line.front() == '\t') {
      if (pending.date.empty()) ++result.orphan_lines;
      pending.lines.push_back({line.substr(1)});
      continue;
    }
    // A heading is committed only with body lines; consecutive headings replace
    // the pending heading, and a leading TAB group retains an empty heading.
    if (!pending.lines.empty()) {
      result.entries.push_back(std::move(pending));
      pending = {};
    }
    pending.date = line;
  }
  if (!pending.lines.empty()) result.entries.push_back(std::move(pending));
  return result;
}

}  // namespace florr::client::core

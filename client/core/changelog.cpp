#include "core/changelog.hpp"

#include "core/localization_data.hpp"

namespace florr::client::core {
namespace {

bool whitespace(char value) noexcept {
  return value == ' ' || value == '\t' || value == '\r' || value == '\n' ||
         value == '\f';
}

}  // namespace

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
  while (!source.empty()) {
    const auto end = source.find('\n');
    auto line = source.substr(0, end);
    if (end == std::string_view::npos) source = {};
    else source.remove_prefix(end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

    std::string_view content = line;
    while (!content.empty() && whitespace(content.front()))
      content.remove_prefix(1);
    if (content.empty()) {
      ++result.ignored_blank_lines;
      continue;
    }
    if (content.front() == '#') {
      ++result.ignored_comments;
      continue;
    }
    if (line.front() == '\t') {
      if (result.entries.empty()) {
        ++result.orphan_lines;
        continue;
      }
      result.entries.back().lines.push_back({line.substr(1)});
      continue;
    }
    result.entries.push_back({line, {}});
  }
  return result;
}

}  // namespace florr::client::core

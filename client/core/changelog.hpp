#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace florr::client::core {

// One raw line beneath a changelog date. The format keeps the leading tab as
// a structural marker; all remaining leading spaces are presentation data.
struct ChangelogEntryLine {
  std::string_view text;
};

struct ChangelogEntry {
  std::string_view date;
  std::vector<ChangelogEntryLine> lines;
};

struct ChangelogDocument {
  std::vector<ChangelogEntry> entries;
  std::size_t ignored_comments{};
  std::size_t ignored_blank_lines{};
  std::size_t orphan_lines{};
};

// Select the embedded changelog for a locale, falling back to en_US. The
// returned view aliases the generated immutable resources.
std::string_view changelog_resource(std::string_view locale) noexcept;

// Parse the exact embedded changelog format: comments and blank lines are
// structural, an unindented line starts a date section, and a TAB-prefixed
// line belongs to the current section. Embedded resources stay borrowed.
ChangelogDocument parse_changelog(std::string_view source);

}  // namespace florr::client::core

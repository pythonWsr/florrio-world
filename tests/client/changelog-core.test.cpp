#include "core/changelog.hpp"

#include <cassert>

namespace core = florr::client::core;

int main() {
  const auto source = core::changelog_resource("en_US");
  assert(!source.empty());
  assert(source.starts_with("# The format for this file is different\n"));
  const auto document = core::parse_changelog(source);
  assert(document.entries.size() == 108);
  assert(document.ignored_comments == 2);
  assert(document.ignored_blank_lines == 108);
  assert(document.orphan_lines == 0);
  assert(document.entries.front().date == "December 21st 2025");
  assert(document.entries.front().lines.size() == 1);
  assert(document.entries.front().lines.front().text ==
         "- A mysterious rift has opened in the garden. It seems to take "
         "flowers back to a simpler time.");
  assert(document.entries[1].date == "November 26th 2025");
  assert(document.entries[1].lines.size() == 4);
  assert(document.entries[1].lines[1].text.starts_with("  They will now"));
  assert(document.entries.back().date == "July 11th 2022");
  assert(document.entries.back().lines.size() == 1);

  // Every generated locale resolves through the immutable resource list.
  assert(!core::changelog_resource("zh_CN").empty());
  assert(!core::changelog_resource("ja_JP").empty());
  assert(!core::changelog_resource("pt_BR").empty());
  assert(!core::changelog_resource("ru_RU").empty());
  assert(!core::changelog_resource("vi_VN").empty());
  assert(!core::changelog_resource("zh_TW").empty());
  assert(core::changelog_resource("unknown") == source);
  assert(core::parse_changelog(core::changelog_resource("ru_RU"))
             .entries.size() == 157);

  const auto custom = core::parse_changelog(
      "\r\n# comment\r\n  # indented comment\r\n\torphan\r\n"
      "Date One\r\n\t- first\r\n\t  continuation\r\n\r\nDate Two\r\n\t- second");
  assert(custom.entries.size() == 2);
  assert(custom.ignored_comments == 2);
  assert(custom.ignored_blank_lines == 2);
  assert(custom.orphan_lines == 1);
  assert(custom.entries[0].date == "Date One");
  assert(custom.entries[0].lines.size() == 2);
  assert(custom.entries[0].lines[0].text == "- first");
  assert(custom.entries[0].lines[1].text == "  continuation");
  assert(custom.entries[1].date == "Date Two");
  assert(custom.entries[1].lines.size() == 1);
  assert(custom.entries[1].lines[0].text == "- second");
  return 0;
}

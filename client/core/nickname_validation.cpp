#include "core/nickname_validation.hpp"

#include "core/nickname_filter_data.hpp"

#include <regex>
#include <string>

namespace florr::client::core {
namespace {

bool separator(char value) noexcept { return value == '_' || value == '-'; }

bool alphanumeric(char value) noexcept {
  return (value >= 'a' && value <= 'z') ||
         (value >= 'A' && value <= 'Z') ||
         (value >= '0' && value <= '9');
}

std::string filter_pattern() {
  std::string pattern{"("};
  auto source = detail::nickname_filter_source;
  bool first = true;
  while (!source.empty()) {
    const auto end = source.find('\n');
    auto line = source.substr(0, end);
    if (end == std::string_view::npos) source = {};
    else source.remove_prefix(end + 1);

    constexpr std::string_view whitespace{" \t\n\v\f\r"};
    const auto begin = line.find_first_not_of(whitespace);
    if (begin == std::string_view::npos) continue;
    line = line.substr(begin, line.find_last_not_of(whitespace) - begin + 1);
    if (!first) pattern += '|';
    pattern += '(';
    pattern += line;
    pattern += ')';
    first = false;
  }
  pattern += ')';
  return pattern;
}

const std::regex& banned_words() {
  static const std::regex expression(
      filter_pattern(),
      std::regex_constants::ECMAScript | std::regex_constants::icase |
          std::regex_constants::optimize);
  return expression;
}

}  // namespace

NicknameRejection validate_nickname(std::string_view raw) {
  if (raw.size() < nickname_minimum_bytes ||
      raw.size() > nickname_maximum_bytes)
    return NicknameRejection::raw_length;

  for (const auto value : raw) {
    if (!alphanumeric(value) && !separator(value))
      return NicknameRejection::invalid_character;
  }
  for (std::size_t index = 1; index < raw.size(); ++index) {
    if (separator(raw[index - 1]) && separator(raw[index]))
      return NicknameRejection::adjacent_separators;
  }

  std::string normalized;
  normalized.reserve(raw.size());
  for (auto value : raw) {
    if (value >= 'A' && value <= 'Z')
      value = static_cast<char>(value + ('a' - 'A'));
    if (!separator(value)) normalized += value;
  }
  if (std::regex_search(normalized, banned_words()))
    return NicknameRejection::banned_word;
  if (normalized == "trader" || normalized == "gambler" ||
      normalized == "oracle")
    return NicknameRejection::reserved_name;
  if (normalized.size() < nickname_minimum_bytes)
    return NicknameRejection::normalized_length;
  return NicknameRejection::none;
}

}  // namespace florr::client::core

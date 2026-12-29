#include "core/nickname_filter_data.hpp"
#include "core/nickname_validation.hpp"

#include <array>
#include <cassert>
#include <string>
#include <string_view>

namespace {

using florr::client::core::NicknameRejection;
using florr::client::core::validate_nickname;

void accepted_names() {
  for (const auto value : {"abc", "AbC_123", "ab_c", "_abc", "abc-", "a_b_c",
                           "1234567890123", "xtrader", "TRADERX", "cass",
                           "class", "oracles", "gambler0", "-AbC_"})
    assert(validate_nickname(value) == NicknameRejection::none);
}

void structural_rules() {
  for (const auto value : {"", "a", "ab", "12345678901234"})
    assert(validate_nickname(value) == NicknameRejection::raw_length);
  for (const auto value : {"a b", "abc!", "abc.", "abc/", "abc\\", "ab\tc"})
    assert(validate_nickname(value) == NicknameRejection::invalid_character);
  assert(validate_nickname("abc\xc3\xa9") ==
         NicknameRejection::invalid_character);
  assert(validate_nickname(std::string_view("abc\0", 4)) ==
         NicknameRejection::invalid_character);

  for (const auto first : {'_', '-'}) {
    for (const auto second : {'_', '-'}) {
      const std::string value{'a', first, second, 'b', 'c'};
      assert(validate_nickname(value) ==
             NicknameRejection::adjacent_separators);
    }
  }
  for (const auto value : {"a_b", "_ab", "ab-", "_a_", "-a-", "a-b"})
    assert(validate_nickname(value) == NicknameRejection::normalized_length);

  assert(validate_nickname("a--!") == NicknameRejection::invalid_character);
  assert(validate_nickname("___") ==
         NicknameRejection::adjacent_separators);
}

void normalized_filtering() {
  for (const auto value : {"trader", "Tra_der", "TRA-DER", "gambler", "oracle",
                           "_Oracle_", "gam-bler"})
    assert(validate_nickname(value) == NicknameRejection::reserved_name);

  for (const auto value : {
           "asshole", "assholes", "bitch", "bitches", "cocks", "cumming",
           "cunts", "dicks", "dumass", "dumbass", "fag", "faggot", "fuuck",
           "fuuuk", "gays", "hentai", "hitler", "hornex", "kys", "n1ga",
           "niglets", "negros", "nipples", "penis", "pussy", "rapist",
           "retards", "rimjob", "sexy", "shit", "sluts", "stfu", "tits",
           "vaginas", "vibrators", "whores", "zorr", "Sh_it", "xxShitxx",
           "xFuCkErx", "s-h_i-t"})
    assert(validate_nickname(value) == NicknameRejection::banned_word);

  for (unsigned value = 0; value < 256; ++value) {
    if ((value >= 'a' && value <= 'z') ||
        (value >= 'A' && value <= 'Z') ||
        (value >= '0' && value <= '9') || value == '_' || value == '-')
      continue;
    const std::array<char, 4> raw{'a', 'b', 'c', static_cast<char>(value)};
    assert(validate_nickname(std::string_view(raw.data(), raw.size())) ==
           NicknameRejection::invalid_character);
  }
}

void packaged_filter() {
  const auto source = florr::client::core::detail::nickname_filter_source;
  assert(source.size() == 290);
  assert(source.ends_with("\xe5\x8d\x8d+\n\xe5\x8d\x90+\n"));
  std::size_t lines{};
  for (const auto value : source) {
    if (value == '\n') ++lines;
  }
  assert(lines == 34);
}

}  // namespace

int main() {
  accepted_names();
  structural_rules();
  normalized_filtering();
  packaged_filter();
}

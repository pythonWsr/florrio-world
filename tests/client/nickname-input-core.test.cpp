#include "core/nickname_input.hpp"

#include <array>
#include <cassert>
#include <string>
#include <string_view>

namespace {

using florr::client::core::bound_nickname_input;
using namespace std::string_view_literals;

void expect(std::string_view input, std::string_view value, bool rewrite) {
  const auto bounded = bound_nickname_input(input);
  assert(bounded.value == value);
  assert(bounded.rewrite_native_value == rewrite);
}

void ascii_and_c_string_boundary() {
  expect("", "", false);
  expect("AbC_-09", "AbC_-09", false);
  expect("1234567890123", "1234567890123", false);
  expect("12345678901234", "1234567890123", true);
  expect("abc\0ignored"sv, "abc", false);
  expect("\0ignored"sv, "", false);
  expect("1234567890123\0ignored"sv, "1234567890123", false);
  expect("12345678901234\0ignored"sv, "1234567890123", true);
  expect("abc\0this suffix is longer than thirteen bytes"sv, "abc", false);
}

void utf8_boundary() {
  const std::array<std::string_view, 4> codepoints{
      "x", "\xc3\xa9", "\xe4\xb8\xad", "\xf0\x9f\x8c\xb8"};
  for (const auto codepoint : codepoints) {
    for (std::size_t prefix_size = 0; prefix_size <= 13; ++prefix_size) {
      const std::string prefix(prefix_size, 'a');
      const std::string input = prefix + std::string{codepoint} + "tail";
      const bool rewrite = input.size() > 13;
      const auto expected = !rewrite
                                ? input
                                : codepoint.size() + prefix.size() <= 13
                                      ? input.substr(0, 13)
                                      : prefix;
      expect(input, expected, rewrite);
    }
    const std::string exact =
        std::string(13 - codepoint.size(), 'a') + std::string{codepoint};
    expect(exact, exact, false);
    expect(exact + "x", exact, true);
  }
  expect("\xe4\xb8\xad\0ignored"sv, "\xe4\xb8\xad", false);
}

void result_owns_its_value() {
  std::string source{"AbC_-09"};
  auto bounded = bound_nickname_input(source);
  source[0] = 'x';
  assert(bounded.value == "AbC_-09");
  assert(!bounded.rewrite_native_value);
}

}  // namespace

int main() {
  ascii_and_c_string_boundary();
  utf8_boundary();
  result_owns_its_value();
}

#include "core/text_normalization.hpp"

#include <cassert>
#include <string>
#include <string_view>

namespace core = florr::client::core;

void expect(std::string_view input, std::string_view text) {
  const auto result = core::normalize_client_text(input);
  assert(result.ok());
  assert(result.text == text);
}

int main() {
  expect({}, {});
  expect("Cr\xc3\xa8me-\xc3\x84", "creme-a");
  expect("\xef\xbc\xa1\xef\xbc\xa2\xef\xbc\xa3", "abc");
  expect("\xc3\x9f", "ss");
  expect("\xe2\x84\xab", "a");
  expect("a\xcc\x81\xcc\xa7", "a");
  expect("\xe1\x84\x80\xe1\x85\xa1\xe1\x86\xa8", "\xea\xb0\x81");
  expect("\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80");
  expect("\xe2\x80\x94\xe2\x88\x95\xe2\x80\x98", "-/'");
  expect(std::string("A\0B", 3), std::string("a\0b", 3));
  for (const auto input : {"\x80", "\xc0\x80", "\xed\xa0\x80",
                           "\xf4\x90\x80\x80", "\xe2\x82"}) {
    const auto result = core::normalize_client_text(input);
    assert(result.error == core::TextNormalizationError::invalid_utf8);
    assert(result.text.empty());
  }
}

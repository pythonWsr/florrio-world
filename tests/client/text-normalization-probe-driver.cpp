#include "core/text_normalization.hpp"

#include "third_party/utf8proc/utf8proc.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

void normalize(std::string_view input) {
  const auto result = florr::client::core::normalize_client_text(input);
  std::cout << static_cast<std::int32_t>(result.error) << ':';
  constexpr char hex[] = "0123456789abcdef";
  for (const unsigned char byte : result.text)
    std::cout << hex[byte >> 4] << hex[byte & 15];
  std::cout << '\n';
}

int main() {
  char operation{};
  while (std::cin >> operation) {
    if (operation == 'S') {
      std::uint32_t first{}, last{};
      std::cin >> first >> last;
      assert(first <= last && last <= 0x10ffff);
      for (auto codepoint = first; codepoint <= last; ++codepoint) {
        if (codepoint >= 0xd800 && codepoint <= 0xdfff) continue;
        std::array<utf8proc_uint8_t, 4> utf8{};
        const auto length = utf8proc_encode_char(codepoint, utf8.data());
        assert(length > 0);
        normalize(std::string(utf8.begin(), utf8.begin() + length));
      }
    } else {
      assert(operation == 'H');
      std::string hex, text;
      std::cin >> hex;
      if (hex != "-") {
        assert(hex.size() % 2 == 0);
        for (std::size_t index = 0; index < hex.size(); index += 2)
          text += static_cast<char>(std::stoul(hex.substr(index, 2), nullptr, 16));
      }
      normalize(text);
    }
    assert(std::cin);
  }
}

#include "core/changelog.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace {
std::string unhex(std::string_view source) {
  if (source == "-") return {};
  std::string result;
  for (std::size_t index = 0; index < source.size(); index += 2)
    result.push_back(static_cast<char>(
        std::stoul(std::string(source.substr(index, 2)), nullptr, 16)));
  return result;
}

void hex(std::string_view source) {
  constexpr char digits[] = "0123456789abcdef";
  std::cout << '"';
  for (const unsigned char value : source)
    std::cout << digits[value >> 4] << digits[value & 15];
  std::cout << '"';
}
}  // namespace

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    const auto source = unhex(line);
    const auto document = florr::client::core::parse_changelog(source);
    std::cout << '[';
    bool first_entry = true;
    for (const auto& entry : document.entries) {
      if (!first_entry) std::cout << ',';
      first_entry = false;
      std::cout << "{\"date\":";
      hex(entry.date);
      std::cout << ",\"lines\":[";
      bool first_line = true;
      for (const auto& value : entry.lines) {
        if (!first_line) std::cout << ',';
        first_line = false;
        hex(value.text);
      }
      std::cout << "]}";
    }
    std::cout << "]\n";
  }
}

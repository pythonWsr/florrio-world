#include "core/nickname_filter_data.hpp"
#include "core/nickname_validation.hpp"

#include <cassert>
#include <charconv>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "filter") {
    std::cout << std::hex << std::setfill('0');
    for (const auto value :
         florr::client::core::detail::nickname_filter_source) {
      std::cout << std::setw(2)
                << static_cast<unsigned>(static_cast<unsigned char>(value));
    }
    std::cout << '\n';
    return 0;
  }

  std::string line;
  while (std::getline(std::cin, line)) {
    assert(line.size() % 2 == 0);
    std::string raw;
    raw.reserve(line.size() / 2);
    for (std::size_t index = 0; index < line.size(); index += 2) {
      unsigned value{};
      const auto parsed = std::from_chars(
          line.data() + index, line.data() + index + 2, value, 16);
      assert(parsed.ec == std::errc{} &&
             parsed.ptr == line.data() + index + 2);
      raw.push_back(static_cast<char>(value));
    }
    std::cout << static_cast<unsigned>(
                     florr::client::core::validate_nickname(raw))
              << '\n';
  }
}

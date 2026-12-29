#include "net/home_profile.hpp"
#include "net/home_profile_snapshot.hpp"

#include <cassert>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::vector<std::byte> unhex(std::string_view value) {
  assert(value.size() % 2 == 0);
  std::vector<std::byte> result;
  result.reserve(value.size() / 2);
  const auto digit = [](char character) -> unsigned {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    assert(false);
    return 0;
  };
  for (std::size_t index = 0; index < value.size(); index += 2) {
    result.push_back(static_cast<std::byte>((digit(value[index]) << 4) |
                                            digit(value[index + 1])));
  }
  return result;
}

}  // namespace

int main() {
  using namespace florr::client::net;
  std::string input;
  while (std::cin >> input) {
    const auto bytes = unhex(input);
    PacketReader reader(bytes);
    const auto profile = read_home_profile(reader);
    assert(profile);
    const auto capacity = home_profile_cache_payload_capacity(*profile);
    assert(capacity);
    std::vector<std::byte> storage(*capacity);
    PacketWriter writer(storage);
    assert(write_home_profile_cache_payload(writer, *profile));
    std::cout << std::hex << std::setfill('0');
    for (const auto byte : writer.bytes()) {
      std::cout << std::setw(2) << std::to_integer<unsigned>(byte);
    }
    std::cout << '\n';
  }
}

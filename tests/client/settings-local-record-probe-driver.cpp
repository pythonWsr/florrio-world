#include <bit>
#include <cassert>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

#include "ui/settings_local_record.hpp"

namespace ui = florr::client::ui;

std::string from_hex(std::string_view source) {
  assert(source.size() % 2 == 0);
  std::string result;
  for (std::size_t index = 0; index < source.size(); index += 2) {
    const auto digit = [](char value) {
      if (value >= '0' && value <= '9') return value - '0';
      if (value >= 'a' && value <= 'f') return value - 'a' + 10;
      assert(false);
      return 0;
    };
    result.push_back(
        static_cast<char>((digit(source[index]) << 4) | digit(source[index + 1])));
  }
  return result;
}

void snapshot(const ui::SettingsLocalRecordOwner& record,
              const ui::SettingsLocalPreferences& preferences) {
  std::cout << "{\"quality\":" << static_cast<unsigned>(preferences.quality)
            << ",\"scaleBits\":" << std::bit_cast<std::uint32_t>(preferences.scale)
            << ",\"favoritesHex\":[";
  bool first = true;
  for (const auto& value : record.favorite_values()) {
    if (!first) std::cout << ',';
    first = false;
    std::cout << '"';
    for (const unsigned char byte : value)
      std::cout << std::hex << std::setw(2) << std::setfill('0')
                << static_cast<unsigned>(byte);
    std::cout << std::dec << '"';
  }
  std::cout << "],\"dirty\":false}";
}

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream input(line);
    int present, quality, override_scale;
    std::uint32_t scale_bits;
    std::string encoded_hex;
    input >> present >> encoded_hex >> quality >> override_scale >> scale_bits;
    ui::SettingsLocalRecordOwner record;
    ui::SettingsLocalPreferences preferences;
    if (present) preferences = record.decode(from_hex(encoded_hex));
    std::cout << "{\"initial\":";
    snapshot(record, preferences);
    if (quality >= 0)
      preferences.quality = static_cast<std::uint8_t>(quality);
    if (override_scale) preferences.scale = std::bit_cast<float>(scale_bits);
    const auto encoded = record.encode(preferences);
    std::cout << ",\"after\":";
    snapshot(record, preferences);
    std::cout << ",\"encoded\":\"" << encoded << "\"}\n";
  }
}

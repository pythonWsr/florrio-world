#include "input/gameplay_input.hpp"
#include "net/gameplay_input_command.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

template <class Value, class Bits>
Value floating() {
  std::string text;
  std::cin >> text;
  return std::bit_cast<Value>(static_cast<Bits>(std::stoull(text, nullptr, 16)));
}

florr::client::input::GameplayInputSample sample() {
  florr::client::input::GameplayInputSample result;
  unsigned rotation;
  std::cin >> result.buttons;
  result.angle = floating<float, std::uint32_t>();
  result.distance = floating<float, std::uint32_t>();
  std::cin >> rotation;
  result.rotation_control = static_cast<std::uint8_t>(rotation);
  result.zoom = floating<float, std::uint32_t>();
  return result;
}

}  // namespace

int main() {
  using namespace florr::client;
  char kind;
  while (std::cin >> kind) {
    if (kind == 'W') {
      const auto value = sample();
      std::array<std::byte, net::gameplay_input_command_max_bytes> bytes{};
      net::PacketWriter writer(bytes);
      if (!net::write_gameplay_input_command(writer, value)) return 1;
      std::cout << std::hex << std::setfill('0');
      for (const auto byte : writer.bytes())
        std::cout << std::setw(2) << std::to_integer<unsigned>(byte);
      std::cout << std::dec << '\n';
    } else if (kind == 'R') {
      const auto value = floating<float, std::uint32_t>();
      std::cout << unsigned(input::gameplay_rotation_control(value)) << '\n';
    } else if (kind == 'P') {
      input::GameplayInputPublication publication;
      unsigned sent_once, pending, force;
      std::cin >> sent_once >> pending >> force;
      publication.sent_once = sent_once;
      publication.pending = pending;
      publication.last_publication_ms = floating<double, std::uint64_t>();
      const auto now = floating<double, std::uint64_t>();
      publication.previous = sample();
      const auto current = sample();
      std::cout << publication.due(current, now, force) << '\n';
    } else {
      return 2;
    }
  }
}

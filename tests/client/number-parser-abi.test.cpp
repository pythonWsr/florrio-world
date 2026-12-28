#include "host/number_parser_abi.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <string_view>

using florr::client::core::LinearMemory;
using florr::client::core::parse_number;
using florr::client::core::parse_number_at;
using florr::client::core::round_extended_to_double;

namespace {

void compatibility_parser_uses_absolute_end_addresses() {
  std::array<std::byte, 256> storage{};
  const LinearMemory memory(storage);
  constexpr std::uint32_t input = 32;
  constexpr std::uint32_t output = 4;
  constexpr std::string_view text = "  -0x1.8p+1tail";
  for (std::size_t index = 0; index < text.size(); ++index) {
    memory.store<std::uint8_t>(
        input, static_cast<std::uint32_t>(index),
        static_cast<std::uint8_t>(text[index]));
  }
  memory.store<std::uint8_t>(input, static_cast<std::uint32_t>(text.size()), 0);

  const auto value = parse_number(memory, input, output);
  assert(value == -3.0);
  assert(memory.load<std::uint32_t>(output) == input + 11);
  assert(parse_number_at(memory, input) == -3.0);
}

void compatibility_parser_stops_at_embedded_nul() {
  std::array<std::byte, 128> storage{};
  const LinearMemory memory(storage);
  constexpr std::uint32_t input = 17;
  constexpr std::uint32_t output = 4;
  constexpr std::string_view prefix = "12";
  for (std::size_t index = 0; index < prefix.size(); ++index) {
    memory.store<std::uint8_t>(
        input, static_cast<std::uint32_t>(index),
        static_cast<std::uint8_t>(prefix[index]));
  }
  memory.store<std::uint8_t>(input, 2, 0);
  memory.store<std::uint8_t>(input, 3, '9');

  assert(parse_number(memory, input, output) == 12.0);
  assert(memory.load<std::uint32_t>(output) == input + 2);
}

void compatibility_rounding_uses_native_binary128() {
  assert(round_extended_to_double(0, 0x3fff000000000000ull) == 1.0);
  assert(round_extended_to_double(0, 0xbfff000000000000ull) == -1.0);

  // Exactly halfway between 1.0 and the next binary64 value rounds to the
  // even endpoint. The binary128 fraction is 2^(112-53) = 2^59.
  assert(round_extended_to_double(0x0800000000000000ull,
                                  0x3fff000000000000ull) == 1.0);

  const auto infinity = round_extended_to_double(
      0, 0x7fff000000000000ull);
  assert(std::isinf(infinity));

  const auto nan = round_extended_to_double(
      1, 0x7fff800000000000ull);
  assert(std::isnan(nan));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    std::array<std::byte, 64> storage{};
    const LinearMemory memory(storage);
    const std::string_view mode(argv[1]);
    if (mode == "invalid-address") parse_number_at(memory, 65);
    if (mode == "invalid-end") parse_number(memory, 0, 64);
    return 1;
  }
  compatibility_parser_uses_absolute_end_addresses();
  compatibility_parser_stops_at_embedded_nul();
  compatibility_rounding_uses_native_binary128();
}

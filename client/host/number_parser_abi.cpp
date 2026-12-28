#include "host/number_parser_abi.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace {

static_assert(sizeof(long double) == 16,
              "client number parsing requires Emscripten binary128 long double");
static_assert(std::numeric_limits<long double>::digits == 113,
              "client number parsing requires binary128 precision");
static_assert(std::numeric_limits<long double>::is_iec559,
              "client number parsing requires IEEE-754 long double");
static_assert(std::endian::native == std::endian::little,
              "Wasm binary128 words must use little-endian storage");

long double unpack_extended(std::uint64_t low, std::uint64_t high) noexcept {
  return std::bit_cast<long double>(std::array<std::uint64_t, 2>{low, high});
}

std::string_view memory_text(florr::client::core::LinearMemory memory,
                             std::uint32_t address) noexcept {
  const auto size = memory.size();
  if (static_cast<std::size_t>(address) > size) __builtin_trap();
  const auto bytes =
      memory.region(address, static_cast<std::uint64_t>(size - address));
  const auto nul = std::find(bytes.begin(), bytes.end(), std::byte{0});
  const auto length = static_cast<std::size_t>(nul - bytes.begin());
  return {reinterpret_cast<const char*>(bytes.data()), length};
}

}  // namespace

namespace florr::client::core {

double round_extended_to_double(std::uint64_t low,
                                std::uint64_t high) noexcept {
  return narrow_extended(unpack_extended(low, high));
}

double parse_number(LinearMemory memory, std::uint32_t address,
                    std::uint32_t end_output) noexcept {
  const auto input = memory_text(memory, address);
  const auto parsed = parse_number(input);
  if (end_output != 0) {
    const auto absolute_end =
        static_cast<std::uint64_t>(address) + parsed.end;
    if (absolute_end > std::numeric_limits<std::uint32_t>::max())
      __builtin_trap();
    memory.store<std::uint32_t>(end_output, 0,
                                static_cast<std::uint32_t>(absolute_end));
  }
  return parsed.value;
}

double parse_number_at(LinearMemory memory, std::uint32_t address) noexcept {
  return parse_number(memory, address, 0);
}

}  // namespace florr::client::core

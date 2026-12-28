#include "host/numeric_format_legacy.hpp"

#include <algorithm>
#include <cstring>

namespace florr::client::core {
namespace {

std::string_view c_string(LinearMemory memory,
                          std::uint32_t address) noexcept {
  if (address > memory.size()) __builtin_trap();
  const auto bytes = memory.region(address, memory.size() - address);
  const auto end = std::find(bytes.begin(), bytes.end(), std::byte{0});
  return {reinterpret_cast<const char*>(bytes.data()),
          static_cast<std::size_t>(end - bytes.begin())};
}

WordPair load_word_pair(LinearMemory memory,
                        std::uint32_t address) noexcept {
  return {memory.load<std::uint32_t>(address),
          memory.load<std::uint32_t>(address, 4)};
}

void store_word_pair(LinearMemory memory, std::uint32_t address,
                     WordPair value) noexcept {
  memory.store<std::uint32_t>(address, 0, value.low);
  memory.store<std::uint32_t>(address, 4, value.high);
}

}  // namespace

void initialize_numeric_format_data(LinearMemory) noexcept {}

std::uint32_t write_four_decimal_digits(LinearMemory memory,
                                        std::uint32_t destination,
                                        std::uint32_t value) noexcept {
  const auto digits = format_four_decimal_digits(value);
  std::memcpy(memory.region(destination, digits.size()).data(), digits.data(),
              digits.size());
  return destination + static_cast<std::uint32_t>(digits.size());
}

void shift_word_pair_left(LinearMemory memory, std::uint32_t address,
                          std::uint32_t distance) noexcept {
  store_word_pair(memory, address,
                  shift_word_pair_left(load_word_pair(memory, address),
                                       distance));
}

void shift_word_pair_right(LinearMemory memory, std::uint32_t address,
                           std::uint32_t distance) noexcept {
  store_word_pair(memory, address,
                  shift_word_pair_right(load_word_pair(memory, address),
                                        distance));
}

std::uint64_t parse_unsigned_integer(LinearMemory memory,
                                     std::uint32_t input,
                                     std::uint32_t end_output,
                                     std::uint32_t base) noexcept {
  const auto parsed = parse_unsigned(c_string(memory, input), base);
  if (end_output != 0) {
    const auto end = parsed.recognized
                         ? input + static_cast<std::uint32_t>(parsed.end)
                         : input;
    memory.store<std::uint32_t>(end_output, 0, end);
  }
  return parsed.value;
}

std::uint32_t scan_byte_range(LinearMemory memory, std::uint32_t first,
                              std::uint32_t last,
                              std::uint32_t byte) noexcept {
  if (last <= first) return first;
  const auto bytes = memory.region(first, last - first);
  const auto view = std::span<const std::uint8_t>(
      reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
  return first + static_cast<std::uint32_t>(
                     scan_first_different(view,
                                          static_cast<std::uint8_t>(byte)));
}

}  // namespace florr::client::core

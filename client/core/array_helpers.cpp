#include "core/array_helpers.hpp"

#include <algorithm>
#include <cstring>

namespace florr::client::core {

bool copy_words_forward(std::span<std::uint32_t> destination,
                        std::span<const std::uint32_t> source) noexcept {
  if (destination.size() < source.size()) return false;
  for (std::size_t index = 0; index < source.size(); ++index) {
    const auto word = source[index];
    destination[index] = word;
  }
  return true;
}

bool copy_words_forward(WordSequence destination,
                        ConstWordSequence source) noexcept {
  constexpr auto width = sizeof(std::uint32_t);
  if (source.bytes.size() % width != 0 ||
      destination.bytes.size() % width != 0 ||
      destination.bytes.size() < source.bytes.size()) {
    return false;
  }
  for (std::size_t first = 0; first < source.bytes.size(); first += width) {
    std::uint32_t word;
    std::memcpy(&word, source.bytes.data() + first, width);
    std::memcpy(destination.bytes.data() + first, &word, width);
  }
  return true;
}

void reverse_bytes(std::span<std::byte> values) noexcept {
  std::reverse(values.begin(), values.end());
}

void reverse_words(std::span<std::uint32_t> values) noexcept {
  std::reverse(values.begin(), values.end());
}

bool reverse_words(WordSequence values) noexcept {
  constexpr auto width = sizeof(std::uint32_t);
  if (values.bytes.size() % width != 0) return false;
  for (std::size_t first = 0; first < values.bytes.size(); first += width) {
    auto word = values.bytes.subspan(first, width);
    std::reverse(word.begin(), word.end());
  }
  std::reverse(values.bytes.begin(), values.bytes.end());
  return true;
}

}  // namespace florr::client::core

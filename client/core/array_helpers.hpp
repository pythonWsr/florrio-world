#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::core {

struct ConstWordSequence {
  std::span<const std::byte> bytes;
};

struct WordSequence {
  std::span<std::byte> bytes;
};

// Unlike std::copy, these operations deliberately support overlap. Every word
// is read before it is written, in ascending sequence order (f810).
// A short destination or a partial word is rejected without changing it.
[[nodiscard]] bool copy_words_forward(
    std::span<std::uint32_t> destination,
    std::span<const std::uint32_t> source) noexcept;
[[nodiscard]] bool copy_words_forward(WordSequence destination,
                                      ConstWordSequence source) noexcept;

void reverse_bytes(std::span<std::byte> values) noexcept;  // f862
void reverse_words(std::span<std::uint32_t> values) noexcept;  // f1117
[[nodiscard]] bool reverse_words(WordSequence values) noexcept;

}  // namespace florr::client::core

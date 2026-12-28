#include "core/array_helpers.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

namespace core = florr::client::core;

void typed_copy_retains_forward_overlap() {
  std::array<std::uint32_t, 5> words{1, 2, 3, 4, 5};
  auto values = std::span(words);
  assert(core::copy_words_forward(values.subspan(1), values.first(4)));
  assert((words == std::array<std::uint32_t, 5>{1, 1, 1, 1, 1}));
  words = {1, 2, 3, 4, 5};
  assert(core::copy_words_forward(values.first(4), values.subspan(1)));
  assert((words == std::array<std::uint32_t, 5>{2, 3, 4, 5, 5}));
  assert(core::copy_words_forward(values, values));
  assert((words == std::array<std::uint32_t, 5>{2, 3, 4, 5, 5}));
  assert(!core::copy_words_forward(values.first(2), values));
  assert((words == std::array<std::uint32_t, 5>{2, 3, 4, 5, 5}));
}

void byte_word_sequences_allow_unaligned_overlap() {
  std::array<std::byte, 16> bytes{};
  for (std::size_t index = 0; index < bytes.size(); ++index)
    bytes[index] = static_cast<std::byte>(index);
  auto values = std::span(bytes);
  assert(core::copy_words_forward(
      core::WordSequence{values.subspan(1, 12)},
      core::ConstWordSequence{values.first(12)}));
  const std::array<std::byte, 16> expected{
      std::byte{0}, std::byte{0}, std::byte{1}, std::byte{2},
      std::byte{3}, std::byte{3}, std::byte{5}, std::byte{6},
      std::byte{7}, std::byte{7}, std::byte{9}, std::byte{10},
      std::byte{11}, std::byte{13}, std::byte{14}, std::byte{15}};
  assert(bytes == expected);
  assert(!core::copy_words_forward(
      core::WordSequence{values.first(12)},
      core::ConstWordSequence{values.first(11)}));
  assert(!core::copy_words_forward(
      core::WordSequence{values.first(11)},
      core::ConstWordSequence{values.first(8)}));
  assert(!core::copy_words_forward(
      core::WordSequence{values.first(4)},
      core::ConstWordSequence{values.first(8)}));
  assert(bytes == expected);
}

void reverse_uses_element_sequences() {
  std::array<std::uint32_t, 5> words{1, 2, 3, 4, 5};
  core::reverse_words(std::span(words));
  assert((words == std::array<std::uint32_t, 5>{5, 4, 3, 2, 1}));

  std::array<std::byte, 14> bytes{};
  for (std::size_t index = 0; index < bytes.size(); ++index)
    bytes[index] = static_cast<std::byte>(index);
  auto values = std::span(bytes);
  assert(core::reverse_words(core::WordSequence{values.subspan(1, 12)}));
  const std::array<std::byte, 14> expected{
      std::byte{0}, std::byte{9}, std::byte{10}, std::byte{11},
      std::byte{12}, std::byte{5}, std::byte{6}, std::byte{7},
      std::byte{8}, std::byte{1}, std::byte{2}, std::byte{3},
      std::byte{4}, std::byte{13}};
  assert(bytes == expected);
  assert(!core::reverse_words(core::WordSequence{values.first(11)}));
  assert(bytes == expected);

  core::reverse_bytes(values.first(5));
  assert(bytes[0] == std::byte{12});
  assert(bytes[4] == std::byte{0});
  core::reverse_bytes({});
  core::reverse_words(std::span<std::uint32_t>{});
  assert(core::reverse_words(core::WordSequence{}));
}

}  // namespace

int main() {
  typed_copy_retains_forward_overlap();
  byte_word_sequences_allow_unaligned_overlap();
  reverse_uses_element_sequences();
}

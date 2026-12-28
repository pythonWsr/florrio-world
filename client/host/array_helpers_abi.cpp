#include "host/array_helpers_abi.hpp"

namespace florr::client::core {

void copy_words_forward(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t count) noexcept {
  if (count == 0) return;
  const auto bytes = static_cast<std::uint64_t>(count) * sizeof(std::uint32_t);
  if (!copy_words_forward(WordSequence{memory.region(destination, bytes)},
                           ConstWordSequence{memory.region(source, bytes)})) {
    __builtin_trap();
  }
}

void reverse_bytes(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept {
  if (first == end) return;
  if (first > end) __builtin_trap();
  reverse_bytes(memory.region(first, end - first));
}

void reverse_words(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept {
  if (first == end) return;
  if (first > end ||
      !reverse_words(WordSequence{memory.region(first, end - first)})) {
    __builtin_trap();
  }
}

}  // namespace florr::client::core

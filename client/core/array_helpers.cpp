#include "core/array_helpers.hpp"

namespace florr::client::core {

void copy_words_forward(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t count) noexcept {
  while (count != 0) {
    memory.store<std::uint32_t>(destination, 0,
                                memory.load<std::uint32_t>(source));
    destination += 4;
    source += 4;
    --count;
  }
}

void reverse_bytes(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept {
  while (first != end) {
    const auto last = end - 1u;
    if (first >= last) return;
    const auto left = memory.load<std::uint8_t>(first);
    const auto right = memory.load<std::uint8_t>(last);
    memory.store<std::uint8_t>(first, 0, right);
    memory.store<std::uint8_t>(last, 0, left);
    ++first;
    end = last;
  }
}

void reverse_words(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept {
  while (first != end) {
    const auto last = end - 4u;
    if (first >= last) return;
    const auto left = memory.load<std::uint32_t>(first);
    const auto right = memory.load<std::uint32_t>(last);
    memory.store<std::uint32_t>(first, 0, right);
    memory.store<std::uint32_t>(last, 0, left);
    first += 4;
    end = last;
  }
}

}  // namespace florr::client::core

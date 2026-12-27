#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

void copy_words_forward(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t count) noexcept;  // f810
void reverse_bytes(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept;  // f862, [first, end)
void reverse_words(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept;  // f1117, [first, end)

}  // namespace florr::client::core

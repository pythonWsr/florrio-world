#pragma once

#include "core/array_helpers.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// Compatibility entry points for f810/f862/f1117. Address interpretation is
// confined to this adapter; semantic callers use the sequence overloads.
void copy_words_forward(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t count) noexcept;
void reverse_bytes(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept;
void reverse_words(LinearMemory memory, std::uint32_t first,
                   std::uint32_t end) noexcept;

}  // namespace florr::client::core

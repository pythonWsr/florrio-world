#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// Writes the boxed scalar payload at destination + 8 and its wasm type tag at
// destination + 0. The third argument is a linear-memory source address.
void write_u32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;  // f5465
void write_u16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;  // f5466
void write_u8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t ignored, std::uint32_t source) noexcept;  // f5467
void write_i32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;  // f5468
void write_i16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;  // f5469
void write_i8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t ignored, std::uint32_t source) noexcept;  // f5470
void write_byte_value(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored, std::uint32_t source) noexcept;  // f5471

}  // namespace florr::client::core

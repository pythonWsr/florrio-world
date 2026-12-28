#pragma once

#include "host/linear_memory.hpp"
#include "core/tagged_value.hpp"

#include <cstdint>

namespace florr::client::host {

void write_tagged_value(core::LinearMemory memory, std::uint32_t destination,
                        const core::TaggedValue& value) noexcept;

}  // namespace florr::client::host

namespace florr::client::core {

void write_u32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;
void write_u16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;
void write_u8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t ignored, std::uint32_t source) noexcept;
void write_i32_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;
void write_i16_value(LinearMemory memory, std::uint32_t destination,
                     std::uint32_t ignored, std::uint32_t source) noexcept;
void write_i8_value(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t ignored, std::uint32_t source) noexcept;
void write_byte_value(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored, std::uint32_t source) noexcept;

}  // namespace florr::client::core

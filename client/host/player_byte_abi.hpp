#pragma once

#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

void decode_player_byte_prefix(core::LinearMemory memory, std::uint32_t reader,
                               std::uint32_t component) noexcept;
std::uint32_t decode_player_byte_sparse(core::LinearMemory memory,
                                       std::uint32_t reader,
                                       std::uint32_t component) noexcept;
void reset_player_byte_fields(core::LinearMemory memory,
                              std::uint32_t component) noexcept;
std::uint32_t read_player_byte_variable(core::LinearMemory memory,
                                       std::uint32_t reader) noexcept;

}  // namespace florr::client::host

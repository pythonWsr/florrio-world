#pragma once

#include <cstdint>

namespace florr::client::net {

// Reader memory is {data, length, byte_cursor, bit_cursor}, four native u32s.
void decode_player_byte_prefix(std::uint32_t reader, std::uint32_t component) noexcept;
std::uint32_t decode_player_byte_sparse(std::uint32_t reader, std::uint32_t component) noexcept;
void reset_player_byte_fields(std::uint32_t component) noexcept;
std::uint32_t read_player_byte_variable(std::uint32_t reader) noexcept;

}  // namespace florr::client::net

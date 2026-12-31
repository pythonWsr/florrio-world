#pragma once

#include <cstddef>

#include "input/gameplay_input.hpp"
#include "packet_writer.hpp"

namespace florr::client::net {

inline constexpr std::size_t gameplay_input_command_max_bytes = 19;

bool write_gameplay_input_command(
    PacketWriter& writer, const input::GameplayInputSample& sample) noexcept;

}  // namespace florr::client::net

#pragma once

#include <cstdint>

namespace florr::client::render {

void render_player_byte(std::uint32_t descriptor, std::uint32_t transform,
                        std::uint32_t value, std::uint32_t rgb) noexcept;
void render_player_frame(std::uint32_t descriptor, std::uint32_t rgb) noexcept;
void reset_commands() noexcept;
const std::uint8_t* command_data() noexcept;
std::uint32_t command_bytes() noexcept;
void set_clock(double milliseconds) noexcept;

}  // namespace florr::client::render

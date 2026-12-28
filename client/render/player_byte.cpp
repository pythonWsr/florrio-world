#include "render/player_byte.hpp"

#include "render/canvas_commands.hpp"

#include <cstdint>

namespace florr::client::render {
namespace {

CanvasCommands commands{};
double now_ms{1000.0};

}  // namespace

CanvasCommands& player_render_command_stream() noexcept { return commands; }
double clock_milliseconds() noexcept { return now_ms; }
void reset_commands() noexcept { commands.clear(); }
const std::uint8_t* command_data() noexcept {
  return reinterpret_cast<const std::uint8_t*>(commands.command_data());
}
std::uint32_t command_bytes() noexcept {
  return static_cast<std::uint32_t>(commands.command_size());
}
void set_clock(double milliseconds) noexcept { now_ms = milliseconds; }

}  // namespace florr::client::render

extern "C" {
__attribute__((export_name("player_render_reset")))
void player_render_reset() { florr::client::render::reset_commands(); }

__attribute__((export_name("player_render_commands")))
const std::uint8_t* player_render_commands() { return florr::client::render::command_data(); }

__attribute__((export_name("player_render_command_bytes")))
std::uint32_t player_render_command_bytes() { return florr::client::render::command_bytes(); }

__attribute__((export_name("player_render_set_clock")))
void player_render_set_clock(double milliseconds) { florr::client::render::set_clock(milliseconds); }
}

#include "ui/wrapped_text.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace ui = florr::client::ui;
namespace render = florr::client::render;
namespace input = florr::client::input;

namespace {

std::string decode(std::string_view hex) {
  if (hex == "-") return {};
  std::string text;
  text.reserve(hex.size() / 2);
  const auto digit = [](char value) {
    return value <= '9' ? value - '0' : value - 'a' + 10;
  };
  for (std::size_t index = 0; index < hex.size(); index += 2)
    text.push_back(static_cast<char>((digit(hex[index]) << 4) |
                                    digit(hex[index + 1])));
  return text;
}

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

void write(const render::CanvasCommands& commands) {
  const auto bytes = commands.command_bytes();
  if (bytes.empty()) {
    std::cout << "- ";
    return;
  }
  constexpr std::string_view digits = "0123456789abcdef";
  for (const auto byte : bytes) {
    const auto value = static_cast<unsigned char>(byte);
    std::cout << digits[value >> 4] << digits[value & 15u];
  }
  std::cout << ' ';
}

double width(void*, std::string_view text, float font_size) noexcept {
  return static_cast<double>(text.size()) * static_cast<double>(font_size) * 0.5;
}

}  // namespace

int main() {
  std::string hex;
  static render::CanvasCommands commands;
  while (std::cin >> hex) {
    const auto font_size = read_float(), width_limit = read_float();
    ui::WrappedTextView view{.context = 77};
    view.clip = {read_float(), read_float(), read_float(), read_float()};
    view.clip_origin = {read_float(), read_float()};
    view.allocated = {read_float(), read_float()};
    for (auto& value : view.transform) value = read_float();
    unsigned join{}, cap{};
    std::cin >> join >> cap;
    view.canvas_state = {join != 0, cap != 0};
    const render::TextMeasurementHost host{.width = width,
                                           .cache_measurements = true};
    render::TextMeasurer measurer(host);
    ui::WrappedText text(decode(hex), font_size);
    text.layout(width_limit, host);
    text.measure(measurer);
    commands.reset();
    ui::render_wrapped_text(commands, measurer, text, width_limit, host, view);
    write(commands);
    commands.reset();
    ui::render_wrapped_text(commands, measurer, text, width_limit, host, view);
    write(commands);
    std::cout << '\n';
  }
}

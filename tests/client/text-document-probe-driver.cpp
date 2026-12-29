#include "ui/text_document.hpp"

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

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

ui::CheckboxColor read_color() {
  ui::CheckboxColor color{};
  for (auto& channel : color) {
    unsigned value{};
    std::cin >> value;
    channel = static_cast<std::uint8_t>(value);
  }
  return color;
}

std::string read_text() {
  std::string hex;
  std::cin >> hex;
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
  std::size_t count{};
  static render::CanvasCommands commands;
  while (std::cin >> count) {
    ui::TextDocument document;
    for (std::size_t index = 0; index < count; ++index) {
      auto& line = document.append_line();
      line.set_minimum_height(read_float());
      unsigned vertical{}, horizontal{};
      std::size_t runs{};
      std::cin >> vertical >> horizontal >> runs;
      line.set_vertical_alignment(static_cast<ui::TextVerticalAlignment>(vertical));
      line.set_horizontal_alignment(
          static_cast<ui::TextHorizontalAlignment>(horizontal));
      for (std::size_t run = 0; run < runs; ++run) {
        const auto text = read_text();
        ui::TextStyle style;
        style.font_size = read_float();
        style.fill = read_color();
        style.outline_ratio = read_float();
        style.stroke = read_color();
        line.append({text, style});
      }
    }
    input::Affine transform{};
    for (auto& value : transform) value = read_float();
    render::TextMeasurer measurer({.width = width, .cache_measurements = true});
    const auto extent = document.measure(measurer);
    std::cout << std::bit_cast<std::uint32_t>(extent.width) << ' '
              << std::bit_cast<std::uint32_t>(extent.height) << ' ';
    ui::TextDocumentMeasurementSurface surface(commands, 0, 0.0f);
    for (unsigned vertical = 0; vertical < 4; ++vertical) {
      for (std::size_t index = 0; index < count; ++index) {
        document.line(index).set_minimum_height(36.0f);
        document.line(index).set_vertical_alignment(
            static_cast<ui::TextVerticalAlignment>(vertical));
      }
      commands.reset();
      ui::render_text_document(commands, measurer, document,
                               {.context = 77,
                                .transform = transform,
                                .origin = {10.0f, 20.0f},
                                .measurement_surface = &surface});
      write(commands);
    }
    std::cout << '\n';
  }
}

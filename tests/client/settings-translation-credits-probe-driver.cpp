#include "ui/settings_translation_credits.hpp"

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

template <typename Range>
void write_hex(const Range& bytes) {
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

void write_color(ui::CheckboxColor color) {
  for (const auto value : color) std::cout << static_cast<unsigned>(value) << ' ';
}

double width(void*, std::string_view text, float font_size) noexcept {
  return static_cast<double>(text.size()) * static_cast<double>(font_size) * 0.5;
}

void write_document(const ui::TextDocument& document) {
  std::cout << document.lines().size() << ' ';
  for (const auto& line : document.lines()) {
    std::cout << std::bit_cast<std::uint32_t>(line.minimum_height()) << ' '
              << static_cast<unsigned>(line.vertical_alignment()) << ' '
              << static_cast<unsigned>(line.horizontal_alignment()) << ' '
              << line.runs().size() << ' ';
    for (const auto& run : line.runs()) {
      write_hex(run.text());
      std::cout << std::bit_cast<std::uint32_t>(run.style().font_size) << ' ';
      write_color(run.style().fill);
      std::cout << std::bit_cast<std::uint32_t>(run.style().outline_ratio) << ' ';
      write_color(run.style().stroke);
    }
  }
}

}  // namespace

int main() {
  std::uint32_t font_bits{}, x_bits{}, y_bits{};
  unsigned red{}, green{}, blue{}, stroke_red{}, stroke_green{}, stroke_blue{};
  unsigned horizontal{}, vertical{};
  input::Affine transform{};
  std::string hex;
  static render::CanvasCommands commands;
  while (std::cin >> font_bits >> red >> green >> blue >> stroke_red >>
         stroke_green >> stroke_blue >> horizontal >> vertical >> x_bits >>
         y_bits) {
    for (auto& value : transform) {
      std::uint32_t bits{};
      std::cin >> bits;
      value = std::bit_cast<float>(bits);
    }
    std::cin >> hex;
    const auto document = ui::make_settings_translation_credits(
        decode(hex),
        {.font_size = std::bit_cast<float>(font_bits),
         .fill = {static_cast<std::uint8_t>(red),
                  static_cast<std::uint8_t>(green),
                  static_cast<std::uint8_t>(blue)},
         .stroke = {static_cast<std::uint8_t>(stroke_red),
                    static_cast<std::uint8_t>(stroke_green),
                    static_cast<std::uint8_t>(stroke_blue)},
         .horizontal = static_cast<ui::TextHorizontalAlignment>(horizontal),
         .vertical = static_cast<ui::TextVerticalAlignment>(vertical)});
    if (!document) {
      std::cout << "0\n";
      continue;
    }
    std::cout << "1 ";
    write_document(*document);
    render::TextMeasurer measurer({.width = width, .cache_measurements = true});
    const auto extent = document->measure(measurer);
    std::cout << std::bit_cast<std::uint32_t>(extent.width) << ' '
              << std::bit_cast<std::uint32_t>(extent.height) << ' ';
    commands.reset();
    ui::TextDocumentMeasurementSurface measurement_surface(commands, 0, 0.0f);
    ui::render_text_document(
        commands, measurer, *document,
        {.context = 77,
         .transform = transform,
         .origin = {std::bit_cast<float>(x_bits), std::bit_cast<float>(y_bits)},
         .measurement_surface = &measurement_surface});
    write_hex(commands.command_bytes());
    std::cout << '\n';
  }
}

#include "ui/settings_credits_text_content.hpp"
#include "ui/settings_scroll_input.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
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
    std::cout << '-';
    return;
  }
  constexpr std::string_view digits = "0123456789abcdef";
  for (const auto byte : bytes) {
    const auto value = static_cast<unsigned char>(byte);
    std::cout << digits[value >> 4] << digits[value & 15u];
  }
}

double width(void*, std::string_view text, float font_size) noexcept {
  return static_cast<double>(text.size()) * static_cast<double>(font_size) * 0.5;
}

}  // namespace

int main() {
  unsigned marker{};
  static render::CanvasCommands commands;
  while (std::cin >> marker) {
    ui::SettingsCreditsTextContent content;
    for (unsigned index = 0; index < 6; ++index)
      content.set_text(static_cast<ui::SettingsCreditsText>(index), read_text());
    const auto translators = read_text();
    if (!content.set_translators(translators)) return 2;
    const ui::CheckboxConstraints outer_constraints{
        {read_float(), read_float()}, {read_float(), read_float()}};
    const auto inset = [](ui::CheckboxExtent extent) {
      return ui::CheckboxExtent{std::max(extent.width - 20.0f, 0.0f),
                                std::max(extent.height - 20.0f, 0.0f)};
    };
    const ui::CheckboxConstraints available{
        inset(outer_constraints.minimum), inset(outer_constraints.maximum)};
    const float infinite = std::numeric_limits<float>::infinity();
    const ui::CheckboxConstraints constraints{
        {available.minimum.width - 16.0f, infinite},
        {available.maximum.width - 16.0f, infinite}};
    const render::TextMeasurementHost host{.width = width,
                                           .cache_measurements = true};
    render::TextMeasurer measurer(host);
    const auto metrics = content.measure(constraints, host, measurer);
    const auto extent = metrics.content.size.minimum;
    const ui::CheckboxExtent viewport{
        std::clamp(extent.width + 16.0f, 0.0f, available.minimum.width),
        std::clamp(extent.height, 0.0f, available.minimum.height)};
    const auto geometry =
        ui::settings_scroll_content_geometry({10.0f, 10.0f}, viewport, {});
    ui::SettingsCreditsTextContentView view{
        .context = 77,
        .transform = geometry.transform,
        .clip = geometry.local_clip};
    std::cout << std::bit_cast<std::uint32_t>(metrics.content.size.minimum.width)
              << ' '
              << std::bit_cast<std::uint32_t>(metrics.content.size.minimum.height)
              << ' ' << std::bit_cast<std::uint32_t>(viewport.width)
              << ' ' << std::bit_cast<std::uint32_t>(viewport.height)
              << ' ';
    commands.reset();
    ui::TextDocumentMeasurementSurface surface(commands, 0, 0.0f);
    view.measurement_surface = &surface;
    content.render_text(commands, measurer, host, metrics, view);
    write(commands);
    std::cout << '\n';
  }
}

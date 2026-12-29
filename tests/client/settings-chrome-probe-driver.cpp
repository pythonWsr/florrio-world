#include "ui/settings_chrome.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>

namespace {
using namespace florr::client;

void draw(ui::CheckboxConstraints limits, bool touch, unsigned selected,
          ui::CheckboxClip clip, const std::array<std::string, 5>& labels) {
  render::TextMeasurer measurer{
      {nullptr,
       [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(std::count_if(
                    text.begin(), text.end(), [](unsigned char byte) {
                      return (byte & 0xc0) != 0x80;
                    })) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  ui::SettingsChrome chrome{measurer};
  chrome.set_labels(labels[0], {labels[1], labels[2], labels[3], labels[4]});
  chrome.set_selected_tab(static_cast<ui::SettingsTab>(selected));
  const auto size = chrome.measure(limits, touch);
  for (const auto value : std::array{
           size.minimum.width, size.minimum.height, size.preferred.width,
           size.preferred.height, size.maximum.width, size.maximum.height})
    std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
  const auto commands = std::make_unique<render::CanvasCommands>();
  input::InputRegistry registry;
  chrome.render(*commands, registry,
                {.surface = 77, .tab_color = {65, 97, 130},
                 .backdrop_color = {65, 97, 130}, .interactive = true,
                 .clip = clip});
  constexpr std::string_view hex = "0123456789abcdef";
  for (const auto byte : commands->command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << hex[value >> 4] << hex[value & 15];
  }
  std::cout << '\n';
  commands->clear();
  chrome.release(*commands, registry);
}

}  // namespace

int main() {
  ui::CheckboxConstraints limits;
  ui::CheckboxClip clip;
  bool touch{};
  unsigned selected{};
  std::array<std::string, 5> labels;
  while (std::cin >> limits.minimum.width >> limits.minimum.height >>
         limits.maximum.width >> limits.maximum.height >> touch >> selected >>
         clip.left >> clip.top >> clip.width >> clip.height >>
         std::quoted(labels[0]) >> std::quoted(labels[1]) >>
         std::quoted(labels[2]) >> std::quoted(labels[3]) >>
         std::quoted(labels[4]))
    draw(limits, touch, selected, clip, labels);
}

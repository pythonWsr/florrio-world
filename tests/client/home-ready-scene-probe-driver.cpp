#include "browser/home_ready_scene.hpp"
#include "core/localization_data.hpp"
#include "input/keyboard.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>

namespace {

using namespace florr::client;

render::TextMeasurementHost text_host() {
  return {nullptr,
          [](void*, std::string_view text, float font_size) noexcept {
            const auto codepoints = std::count_if(
                text.begin(), text.end(), [](unsigned char byte) {
                  return (byte & 0xc0) != 0x80;
                });
            return static_cast<double>(codepoints) * font_size * 0.5;
          },
          nullptr, nullptr, false, true};
}

void draw(unsigned mask, bool locked, bool guest_limited) {
  render::TextMeasurer measurer{text_host()};
  core::LocalizationCatalog catalog;
  const auto loaded = catalog.load_resources(core::resources());
  assert(loaded.invalid == 0);
  browser::HomeReadyScene scene{measurer, catalog};
  scene.refresh_labels();
  scene.set_state({
      .owner_present = true,
      .profile_fresh = true,
      .profile = ui::HomeReadyProfileFacts{
          .available_biomes = static_cast<std::uint16_t>(mask),
          .selected_biome = 1,
          .hel_lock_until = locked ? 101.0 : 100.0,
          .guest_limited = guest_limited},
      .nickname = guest_limited ? "" : "A",
      .world_unix_seconds = 100.0,
  });
  const auto size = scene.measure({{640.0f, 608.0f}, {640.0f, 608.0f}});
  for (const auto value : std::array{
           size.minimum.width, size.minimum.height,
           size.preferred.width, size.preferred.height,
           size.maximum.width, size.maximum.height}) {
    std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
  }
  input::InputRegistry registry;
  const input::Keyboard keyboard;
  const auto commands = std::make_unique<render::CanvasCommands>();
  scene.begin_frame();
  scene.render(*commands, registry, 77, {1, 0, 0, 1, 0, 0},
               {nullptr, [](void*) noexcept { return 0.0; }}, keyboard, false);
  constexpr std::string_view hex = "0123456789abcdef";
  for (const auto byte : commands->command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << hex[value >> 4] << hex[value & 15];
  }
  std::cout << '\n';
  registry.reset();
  commands->clear();
  scene.release(*commands);
}

}  // namespace

int main() {
  unsigned mask{};
  bool locked{}, guest_limited{};
  while (std::cin >> mask >> locked >> guest_limited) {
    draw(mask, locked, guest_limited);
  }
}

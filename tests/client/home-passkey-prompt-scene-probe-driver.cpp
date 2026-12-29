#include "browser/home_passkey_prompt.hpp"
#include "core/localization_data.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

namespace {

using namespace florr::client;

double from_bits(const std::string& text) {
  std::uint64_t bits{};
  const auto result =
      std::from_chars(text.data(), text.data() + text.size(), bits, 16);
  assert(result.ec == std::errc{} && result.ptr == text.data() + text.size());
  return std::bit_cast<double>(bits);
}

void draw(double start, double now, unsigned facts, unsigned operation,
          ui::CheckboxConstraints constraints, ui::CheckboxClip clip) {
  render::TextMeasurer measurer{
      {nullptr,
       [](void*, std::string_view text, float font_size) noexcept {
         const auto count = std::count_if(text.begin(), text.end(),
             [](unsigned char byte) { return (byte & 0xc0) != 0x80; });
         return static_cast<double>(count) * font_size * 0.5;
       },
       nullptr, nullptr, false, true}};
  core::LocalizationCatalog catalog;
  const auto loaded = catalog.load_resources(core::resources());
  assert(loaded.invalid == 0);
  browser::HomePasskeyPromptScene scene{measurer, catalog};
  scene.refresh_labels();
  scene.set_provider_button_width(248.0f);
  input::InputRegistry registry;
  const auto commands = std::make_unique<render::CanvasCommands>();
  double clock = start;
  const core::ScalarClock time{&clock, [](void* user) noexcept {
                                return *static_cast<double*>(user);
                              }};
  scene.set_state({.browser_supports_passkeys = true,
                   .profile_fresh = true,
                   .account_present = true,
                   .displayed_level = 50});
  (void)scene.measure(constraints);
  scene.render(*commands, registry, 77, {1, 0, 0, 1, 0, 0}, time);
  registry.reset();
  commands->clear();
  scene.set_state({
      .browser_supports_passkeys = (facts & 1) != 0,
      .profile_fresh = (facts & 2) != 0,
      .account_present = (facts & 4) != 0,
      .displayed_level = facts & 8 ? 50u : 49u,
      .profile_suppresses_prompt = (facts & 16) != 0,
      .operation_in_flight = (facts & 32) != 0,
      .operation = operation == 2 ? browser::PasskeyLinkOperation::link_passkey
          : operation == 1 ? browser::PasskeyLinkOperation::other
                           : browser::PasskeyLinkOperation::idle});
  clock = now;
  const auto size = scene.measure(constraints);
  for (const auto value : std::array{
           size.minimum.width, size.minimum.height,
           size.preferred.width, size.preferred.height,
           size.maximum.width, size.maximum.height}) {
    std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
  }
  scene.render(*commands, registry, 77, {1, 0, 0, 1, 0, 0}, time, clip);
  std::cout << scene.session().timer_started << ' ' << std::hex
            << std::bit_cast<std::uint64_t>(scene.session().timer_started_at_ms)
            << std::dec << ' ' << scene.skip_enabled() << ' ';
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
  std::string start, now;
  unsigned facts{}, operation{};
  ui::CheckboxConstraints constraints;
  ui::CheckboxClip clip;
  while (std::cin >> start >> now >> facts >> operation >>
         constraints.minimum.width >> constraints.minimum.height >>
         constraints.maximum.width >> constraints.maximum.height >>
         clip.left >> clip.top >> clip.width >> clip.height) {
    draw(from_bits(start), from_bits(now), facts, operation, constraints, clip);
  }
}

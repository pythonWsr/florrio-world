#include "ui/settings_credits_links.hpp"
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
#include <vector>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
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
  const auto digit = [](char value) {
    return value <= '9' ? value - '0' : value - 'a' + 10;
  };
  std::string result;
  for (std::size_t index = 0; index < hex.size(); index += 2)
    result.push_back(static_cast<char>((digit(hex[index]) << 4) |
                                      digit(hex[index + 1])));
  return result;
}

void write_commands(const render::CanvasCommands& commands) {
  if (commands.command_bytes().empty()) {
    std::cout << '-';
    return;
  }
  constexpr std::string_view digits = "0123456789abcdef";
  for (const auto byte : commands.command_bytes()) {
    const auto value = static_cast<unsigned char>(byte);
    std::cout << digits[value >> 4] << digits[value & 15u];
  }
}

struct Action {
  ui::SettingsCreditsLink kind;
  std::size_t registrations;
  std::size_t command_bytes;
};

struct Actions {
  input::InputRegistry& registry;
  render::CanvasCommands& commands;
  std::vector<Action> values;

  ui::SettingsCreditsLinkActions sink() {
    return {this, [](void* opaque, ui::SettingsCreditsLink kind) {
              auto& actions = *static_cast<Actions*>(opaque);
              actions.values.push_back({kind, actions.registry.registration_count(),
                                        actions.commands.command_size()});
            }};
  }
};

}  // namespace

int main() {
  unsigned marker{};
  static render::CanvasCommands commands;
  while (std::cin >> marker) {
    ui::SettingsCreditsTextContent content;
    for (unsigned index = 0; index < 6; ++index)
      content.set_text(static_cast<ui::SettingsCreditsText>(index), read_text());
    ui::SettingsCreditsLinksOwner links;
    links.set_label(ui::SettingsCreditsLink::privacy_policy, read_text());
    links.set_label(ui::SettingsCreditsLink::terms_of_service, read_text());
    const ui::CheckboxConstraints outer{
        {read_float(), read_float()}, {read_float(), read_float()}};
    double width_factor{};
    std::cin >> width_factor;
    input::InputRegistry registry;
    for (const auto kind : {ui::SettingsCreditsLink::privacy_policy,
                            ui::SettingsCreditsLink::terms_of_service}) {
      auto& button = links.control(kind);
      unsigned current{}, down{}, hovered{}, released{}, key{}, active{}, completed{};
      std::cin >> current >> down >> hovered >> released >> key
               >> active >> completed;
      button.target.id = {1u + static_cast<unsigned>(kind)};
      button.target.pointer = {
          {registry.generation().value - (current ? 0u : 1u)},
          static_cast<bool>(down), false, static_cast<bool>(released), false,
          static_cast<bool>(hovered), active, completed};
      button.keyboard_activation_down = key;
    }
    const render::TextMeasurementHost host{
        .context = &width_factor,
        .width = [](void* opaque, std::string_view text, float size) noexcept {
          return static_cast<double>(text.size()) * size *
                 *static_cast<double*>(opaque);
        },
        .cache_measurements = true};
    render::TextMeasurer measurer(host);
    const auto inset = [](ui::CheckboxExtent extent) {
      return ui::CheckboxExtent{std::max(extent.width - 20.0f, 0.0f),
                                std::max(extent.height - 20.0f, 0.0f)};
    };
    const ui::CheckboxConstraints available{inset(outer.minimum),
                                             inset(outer.maximum)};
    const float infinite = std::numeric_limits<float>::infinity();
    const auto metrics = content.measure(
        {{available.minimum.width - 16.0f, infinite},
         {available.maximum.width - 16.0f, infinite}},
        host, measurer);
    const auto extent = metrics.content.size.minimum;
    const ui::CheckboxExtent viewport{
        std::clamp(extent.width + 16.0f, 0.0f, available.minimum.width),
        std::clamp(extent.height, 0.0f, available.minimum.height)};
    ui::SettingsScrollMotion motion;
    ui::advance_settings_scroll(
        motion, {.viewport = viewport,
                 .content = {viewport.width, extent.height},
                 .elapsed_ms = 16.0});
    const auto geometry =
        ui::settings_scroll_content_geometry({10, 10}, viewport, motion);
    Actions actions{registry, commands, {}};
    commands.reset();
    struct LinksRenderer {
      ui::SettingsCreditsLinksOwner& links;
      input::InputRegistry& registry;
      Actions& actions;
    } link_renderer{links, registry, actions};
    content.render_text(
        commands, measurer, host, metrics,
        {.context = 77,
         .transform = geometry.transform,
         .clip = geometry.local_clip,
         .input_clip = input::ScreenClip{
             10, 10, 10 + viewport.width, 10 + viewport.height}},
        {&link_renderer,
         [](void* opaque, render::CanvasCommands& commands,
            render::TextMeasurer& measurer,
            const ui::SettingsCreditsLinksMetrics& metrics,
            const ui::SettingsCreditsLinksView& view) {
           auto& renderer = *static_cast<LinksRenderer*>(opaque);
           renderer.links.render(commands, renderer.registry, measurer, metrics,
                                 view, renderer.actions.sink());
         }});
    std::cout << actions.values.size();
    for (const auto& action : actions.values)
      std::cout << ' ' << static_cast<unsigned>(action.kind) << ' '
                << action.registrations << ' ' << action.command_bytes;
    for (const auto kind : {ui::SettingsCreditsLink::privacy_policy,
                            ui::SettingsCreditsLink::terms_of_service}) {
      const auto& button = links.control(kind);
      std::cout << ' ' << button.interaction_registered;
      if (button.interaction_registered) {
        const auto& region = button.target.region;
        const input::Point center{(region[0].x + region[2].x) * 0.5f,
                                   (region[0].y + region[2].y) * 0.5f};
        std::cout << ' ' << input::contains(region, center);
        for (const auto& point : button.target.region)
          std::cout << ' ' << std::bit_cast<std::uint32_t>(point.x) << ' '
                    << std::bit_cast<std::uint32_t>(point.y);
      }
    }
    std::cout << ' ';
    write_commands(commands);
    std::cout << '\n';
    links.release(registry);
  }
}

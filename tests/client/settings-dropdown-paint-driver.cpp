#include "ui/settings_dropdown.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace florr::client;

namespace {

struct MetricsFixture {
  double factor{};
  render::CanvasCommands* commands{};
};

double text_width(void* context, std::string_view text, float font_size) noexcept {
  auto& fixture = *static_cast<MetricsFixture*>(context);
  fixture.commands->set_font_size(1, font_size);
  std::size_t codepoints{};
  for (const auto byte : text)
    if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) ++codepoints;
  return static_cast<double>(codepoints) * font_size * fixture.factor;
}

bool read(float& value) {
  std::uint32_t bits{};
  if (!(std::cin >> bits)) return false;
  value = std::bit_cast<float>(bits);
  return true;
}

bool read(ui::CheckboxColor& value) {
  for (auto& channel : value) {
    unsigned item{};
    if (!(std::cin >> item) || item > 255) return false;
    channel = static_cast<std::uint8_t>(item);
  }
  return true;
}

ui::SettingsDropdownLabels labels(ui::SettingsDropdown kind) {
  const auto title = kind == ui::SettingsDropdown::realm ? "Realm"
      : kind == ui::SettingsDropdown::quality ? "Quality" : "Language";
  return {title, "Automatic", {"Low", "Medium", "High"}};
}

void write(const render::CanvasCommands& commands) {
  constexpr std::string_view digits{"0123456789abcdef"};
  std::cout << '"';
  for (const auto byte : commands.command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << digits[value >> 4] << digits[value & 15];
  }
  std::cout << '"';
}

int closed(ui::SettingsDropdownOwner& owner, render::CanvasCommands& commands) {
  std::uint32_t selected{};
  unsigned focus{}, background{};
  ui::CheckboxExtent extent;
  ui::SettingsDropdownPaintContext context{.canvas = 77};
  ui::SettingsDropdownStyle style;
  if (!(std::cin >> selected >> focus) || !read(extent.width) ||
      !read(extent.height)) return 2;
  for (auto& value : context.transform)
    if (!read(value)) return 2;
  if (!(std::cin >> background) || !read(style.fill) || !read(style.stroke) ||
      !read(style.arrow) || !read(style.line_width)) return 2;
  style.background_visible = background != 0;
  owner.restore_state({selected, 0, false});
  commands.clear();
  owner.render_closed(commands, context, extent,
                      static_cast<ui::SettingsDropdownFocus>(focus), style);
  std::cout << "{\"commandsHex\":";
  write(commands);
  std::cout << ",\"selected\":" << owner.state().selected << '}';
  return 0;
}

int row(ui::SettingsDropdownOwner& owner, render::CanvasCommands& commands) {
  std::uint32_t selected{};
  unsigned focus{}, fill{}, fit{}, alignment{};
  ui::SettingsDropdownSizing sizing;
  ui::CheckboxConstraints constraints;
  ui::CheckboxClip clip;
  input::Point clip_origin;
  ui::SettingsDropdownPaintContext context{.canvas = 77};
  if (!(std::cin >> selected >> focus >> fill >> fit >> alignment) ||
      !read(sizing.height) || !read(constraints.minimum.width) ||
      !read(constraints.minimum.height) || !read(constraints.maximum.width) ||
      !read(constraints.maximum.height) || !read(clip.left) || !read(clip.top) ||
      !read(clip.width) || !read(clip.height) ||
      !read(clip_origin.x) || !read(clip_origin.y)) return 2;
  for (auto& value : context.transform)
    if (!read(value)) return 2;
  sizing.fill_width = fill != 0;
  sizing.fit_options = fit != 0;
  owner.set_sizing(sizing);
  owner.restore_state({selected, 0, false});
  commands.clear();
  const auto metrics = owner.measure(constraints);
  const auto anchor = owner.render_row(
      commands, context,
      {.metrics = metrics,
       .vertical_alignment = static_cast<ui::CheckboxAlignment>(alignment),
       .clip = clip,
       .clip_origin = clip_origin,
       .focus = static_cast<ui::SettingsDropdownFocus>(focus)});
  std::cout << "{\"commandsHex\":";
  write(commands);
  std::cout << ",\"selected\":" << owner.state().selected << ",\"anchor\":";
  if (anchor) {
    std::cout << '[';
    const std::array values{anchor->origin.x, anchor->origin.y, anchor->scale.x,
                            anchor->scale.y, anchor->allocated_width};
    for (std::size_t index = 0; index < values.size(); ++index) {
      if (index) std::cout << ',';
      std::cout << std::bit_cast<std::uint32_t>(values[index]);
    }
    std::cout << ']';
  } else {
    std::cout << "null";
  }
  std::cout << '}';
  return 0;
}

}  // namespace

int main() {
  static render::CanvasCommands commands;
  MetricsFixture fixture{.commands = &commands};
  if (!(std::cin >> fixture.factor)) return 2;
  render::TextMeasurer measurer({&fixture, text_width, nullptr, nullptr, false, true});
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm,
                                  labels(ui::SettingsDropdown::realm), 0);
  ui::SettingsDropdownOwner quality(measurer, ui::SettingsDropdown::quality,
                                    labels(ui::SettingsDropdown::quality), 2);
  ui::SettingsDropdownOwner language(measurer, ui::SettingsDropdown::language,
                                     labels(ui::SettingsDropdown::language), 0);
  unsigned operation{}, kind{};
  while (std::cin >> operation >> kind) {
    auto& owner = kind == 0 ? realm : kind == 1 ? quality : language;
    const auto result = operation == 0 ? closed(owner, commands)
        : operation == 1 ? row(owner, commands) : 3;
    if (result) return result;
    std::cout << '\n';
  }
}

#include "ui/settings_standard_content_renderer.hpp"
#include "ui/settings_scroll_input.hpp"
#include "ui/settings_scroll_layout.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {

constexpr std::array fields{
    ui::SettingField::auto_join_squads, ui::SettingField::receive_squad_invites,
    ui::SettingField::hide_other_petals, ui::SettingField::equip_drops,
    ui::SettingField::show_damage_numbers, ui::SettingField::screen_shake,
    ui::SettingField::live_icons, ui::SettingField::touch_controls,
    ui::SettingField::keyboard_movement, ui::SettingField::movement_helper,
    ui::SettingField::auto_search_petals, ui::SettingField::fixed_joystick,
    ui::SettingField::invert_attack, ui::SettingField::invert_defend,
    ui::SettingField::auto_save_loadout};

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

struct Host {
  render::CanvasCommands& commands;
  double factor{};

  static double width(void* opaque, std::string_view text,
                      float font_size) noexcept {
    auto& host = *static_cast<Host*>(opaque);
    host.commands.set_font_size(1, font_size);
    std::size_t codepoints{};
    for (const auto byte : text)
      if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) ++codepoints;
    return static_cast<double>(codepoints) * font_size * host.factor;
  }
};

double clock(void*) noexcept { return 1000.0; }

ui::SettingsDropdownLabels dropdown_labels(ui::SettingsDropdown kind) {
  const auto title = kind == ui::SettingsDropdown::realm ? "Realm"
      : kind == ui::SettingsDropdown::quality ? "Quality" : "Language";
  return {title, "Automatic", {"Low", "Medium", "High"}};
}

}  // namespace

int main() {
  static render::CanvasCommands commands;
  unsigned marker{};
  while (std::cin >> marker) {
    Host fixture{commands};
    std::cin >> fixture.factor;
    const render::TextMeasurementHost host{
        .context = &fixture, .width = Host::width, .cache_measurements = true};
    render::TextMeasurer measurer(host);
    ui::SettingsStandardContent content(measurer, host);
    for (unsigned index = 0; index < 15; ++index) {
      unsigned field{};
      std::cin >> field;
      content.set_label(static_cast<ui::SettingField>(field), read_text());
    }
    content.set_language_warning(read_text());
    content.set_auto_save_help(read_text());
    ui::SettingsDropdownOwner realm(
        measurer, ui::SettingsDropdown::realm,
        dropdown_labels(ui::SettingsDropdown::realm), 0);
    ui::SettingsDropdownOwner quality(
        measurer, ui::SettingsDropdown::quality,
        dropdown_labels(ui::SettingsDropdown::quality), 2);
    ui::SettingsDropdownOwner language(
        measurer, ui::SettingsDropdown::language,
        dropdown_labels(ui::SettingsDropdown::language), 0);
    const ui::SettingsStandardDropdowns dropdowns{&language, &realm, &quality};
    unsigned tab{}, mobile{}, observed{}, desktop{}, devices{}, values{}, warm{};
    unsigned join{}, cap{};
    std::cin >> tab >> mobile >> observed >> desktop >> devices >> values >> warm;
    const ui::CheckboxConstraints page_constraints{
        {read_float(), read_float()}, {read_float(), read_float()}};
    const florr::client::input::Point origin{read_float(), read_float()};
    ui::SettingsScrollMotion motion;
    motion.displayed = {read_float(), read_float()};
    motion.scale = read_float();
    std::cin >> join >> cap;
    for (const auto field : fields)
      content.bind(field,
                   {.value = (values & (1u << static_cast<unsigned>(
                                             field))) != 0,
                    .initialized = true});
    const auto selected = static_cast<ui::SettingsTab>(tab);
    ui::SettingsScrollLayoutStyle style;
    if (warm) style = {1.0f, 8.0f, 0.0f, 8.0f};
    const auto viewport_constraints =
        ui::settings_scroll_view_constraints(selected, page_constraints);
    const auto constraints =
        ui::settings_scroll_content_constraints(viewport_constraints, style);
    const auto metrics = content.measure(
        {.tab = selected,
         .constraints = constraints,
         .input_facts = {mobile != 0, observed != 0,
                         static_cast<std::int32_t>(devices)},
         .input_mode = {desktop != 0}},
        dropdowns);
    if (!metrics) return 2;
    const auto layout = ui::measure_settings_scroll_layout(
        viewport_constraints, metrics->stack.size, style);
    const auto geometry = ui::settings_scroll_content_geometry(
        {origin.x + 10.0f, origin.y + 10.0f},
        layout.viewport.minimum, motion);
    commands.reset();
    florr::client::input::InputRegistry registry;
    const auto rendered = content.render(
        commands, registry, *metrics,
        {.context = 77,
         .transform = geometry.transform,
         .clip = geometry.local_clip,
         .canvas_state = {join != 0, cap != 0},
         .clock = {nullptr, clock}},
        dropdowns);
    std::cout << std::bit_cast<std::uint32_t>(metrics->stack.size.minimum.width)
              << ' '
              << std::bit_cast<std::uint32_t>(metrics->stack.size.minimum.height)
              << ' '
              << std::bit_cast<std::uint32_t>(layout.viewport.minimum.width)
              << ' '
              << std::bit_cast<std::uint32_t>(layout.viewport.minimum.height)
              << ' ' << rendered.checkbox_count << ' ';
    for (const auto& checkbox : rendered.checkbox_regions()) {
      std::cout << static_cast<unsigned>(checkbox.field) << ' ';
      for (const auto point : checkbox.region)
        std::cout << std::bit_cast<std::uint32_t>(point.x) << ' '
                  << std::bit_cast<std::uint32_t>(point.y) << ' ';
    }
    write(commands);
    std::cout << '\n';
    content.release(registry);
  }
}

#include "ui/settings_dropdown.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

using namespace florr::client;

namespace {

struct MetricsFixture {
  double factor{};
};

double text_width(void* context, std::string_view text, float font_size) noexcept {
  std::size_t codepoints{};
  for (const auto byte : text)
    if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) ++codepoints;
  return static_cast<double>(codepoints) * font_size *
         static_cast<MetricsFixture*>(context)->factor;
}

bool read(float& value) {
  std::uint32_t bits{};
  if (!(std::cin >> bits)) return false;
  value = std::bit_cast<float>(bits);
  return true;
}

void write(float value) {
  std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
}

void write(ui::CheckboxExtent value) {
  write(value.width);
  write(value.height);
}

void write(ui::CheckboxConstraints value) {
  write(value.minimum);
  write(value.maximum);
}

void write(ui::CheckboxSizeRange value) {
  write(value.minimum);
  write(value.preferred);
  write(value.maximum);
}

ui::SettingsDropdownLabels labels(ui::SettingsDropdown kind) {
  const auto title = kind == ui::SettingsDropdown::realm ? "Realm"
      : kind == ui::SettingsDropdown::quality ? "Quality" : "Language";
  return {title, "Automatic", {"Low", "Medium", "High"}};
}

void write_snapshot(const ui::SettingsDropdownOwner& owner) {
  const auto state = owner.state();
  const auto sizing = owner.sizing();
  std::cout << "{\"selected\":" << state.selected << ",\"hover\":" << state.hover
            << ",\"fillWidth\":" << (sizing.fill_width ? "true" : "false")
            << ",\"fitOptions\":" << (sizing.fit_options ? "true" : "false")
            << ",\"height\":" << sizing.height
            << ",\"label\":" << std::quoted(std::string(owner.label().text()))
            << ",\"fontSize\":" << owner.label().font_size()
            << ",\"outlineRatio\":" << std::setprecision(17) << 0.12f
            << ",\"options\":[";
  bool first = true;
  for (const auto& option : owner.options()) {
    if (!first) std::cout << ',';
    first = false;
    std::cout << "{\"label\":" << std::quoted(std::string(option.label.text()))
              << ",\"value\":";
    if (const auto* realm = std::get_if<ui::SettingsRealmChoice>(&option.value))
      std::cout << std::quoted(realm->realm);
    else if (const auto* language =
                 std::get_if<ui::SettingsLanguageChoice>(&option.value))
      std::cout << std::quoted(language->locale);
    else
      std::cout << static_cast<unsigned>(std::get<ui::SettingsQuality>(option.value));
    std::cout << ",\"fontSize\":" << option.label.font_size()
              << ",\"outlineRatio\":" << option.outline_ratio << '}';
  }
  std::cout << "]}";
}

int measure(ui::SettingsDropdownOwner& owner) {
  ui::SettingsDropdownSizing sizing;
  ui::CheckboxConstraints constraints;
  std::uint32_t selected{};
  unsigned fill{}, fit{};
  if (!(std::cin >> selected >> fill >> fit) ||
      !read(sizing.height) || !read(constraints.minimum.width) ||
      !read(constraints.minimum.height) || !read(constraints.maximum.width) ||
      !read(constraints.maximum.height)) return 2;
  sizing.fill_width = fill != 0;
  sizing.fit_options = fit != 0;
  owner.restore_state({selected, 0, false});
  owner.set_sizing(sizing);
  const auto metrics = owner.measure(constraints);
  write(metrics.size);
  write(metrics.remaining_constraints);
  for (const auto& cell : metrics.cells) {
    write(cell.constraints);
    write(cell.size);
  }
  return 0;
}

int keyboard(ui::SettingsDropdownOwner& owner) {
  ui::SettingsDropdownState state;
  unsigned initialized{}, focus{}, up{}, down{};
  if (!(std::cin >> state.selected >> state.hover >> initialized >>
        focus >> up >> down)) return 2;
  state.hover_initialized = initialized != 0;
  owner.restore_state(state);
  const bool active = owner.advance_popup_keyboard(
      static_cast<ui::SettingsDropdownFocus>(focus), up != 0, down != 0);
  const auto after = owner.state();
  std::cout << after.selected << ' ' << after.hover << ' '
            << after.hover_initialized << ' ' << active << ' ';
  return 0;
}

}  // namespace

int main() {
  MetricsFixture fixture;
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
    int result{};
    if (operation == 0) {
      write_snapshot(owner);
    } else if (operation == 1) {
      result = measure(owner);
    } else if (operation == 2) {
      result = keyboard(owner);
    } else if (operation == 3) {
      unsigned focus{};
      if (!(std::cin >> focus)) return 2;
      std::cout << static_cast<unsigned>(
          owner.release_focus(static_cast<ui::SettingsDropdownFocus>(focus))) << ' ';
    } else {
      return 3;
    }
    if (result) return result;
    std::cout << '\n';
  }
}

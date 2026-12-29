#include "ui/settings_credits.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace ui = florr::client::ui;

namespace {

bool read(float& value) {
  std::uint32_t bits{};
  if (!(std::cin >> bits)) {
    return false;
  }
  value = std::bit_cast<float>(bits);
  return true;
}

bool read(ui::CheckboxExtent& value) {
  return read(value.width) && read(value.height);
}

bool read(ui::CheckboxConstraints& value) {
  return read(value.minimum) && read(value.maximum);
}

bool read(ui::CheckboxTextMetrics& value) {
  return read(value.measured_width) && read(value.font_size) && read(value.outline_ratio);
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

void write(const ui::SettingsCreditsStackMetrics& value) {
  write(value.size);
  write(value.remaining_constraints);
  std::cout << value.count << ' ';
  for (const auto& cell : value.content()) {
    std::cout << static_cast<unsigned>(cell.kind) << ' ' << cell.index << ' ';
    write(cell.constraints);
    write(cell.size);
  }
}

struct Fixture {
  std::array<ui::CheckboxExtent, 6> wrapped{};
  std::array<ui::CheckboxTextMetrics, 12> names{};
  ui::CheckboxExtent translators{};
  std::array<float, 6> measured_widths{};

  static ui::CheckboxExtent text(void* context, const ui::SettingsCreditsTextDescriptor& descriptor,
                                 float width) noexcept {
    auto& self = *static_cast<Fixture*>(context);
    const auto index = static_cast<std::size_t>(descriptor.kind);
    self.measured_widths[index] = width;
    return self.wrapped[index];
  }

  static ui::CheckboxTextMetrics name(void* context, std::string_view text) noexcept {
    const auto names = ui::settings_credits_special_thanks();
    for (std::size_t index = 0; index < names.size(); ++index) {
      if (names[index] == text) {
        return static_cast<Fixture*>(context)->names[index];
      }
    }
    __builtin_trap();
  }

  static ui::CheckboxExtent translator_names(void* context) noexcept {
    return static_cast<Fixture*>(context)->translators;
  }
};

}  // namespace

int main() {
  unsigned present{};
  while (std::cin >> present) {
    Fixture fixture;
    ui::CheckboxConstraints constraints;
    if (!read(constraints)) {
      return 2;
    }
    for (auto& extent : fixture.wrapped) {
      if (!read(extent)) {
        return 2;
      }
    }
    for (auto& name : fixture.names) {
      if (!read(name)) {
        return 2;
      }
    }
    if (!read(fixture.translators)) {
      return 2;
    }
    const auto result = ui::measure_settings_credits_content(
        constraints,
        {&fixture, Fixture::text, Fixture::name, Fixture::translator_names, present != 0});
    write(result.content);
    write(result.special_thanks);
    write(result.translators);
    write(result.links.size);
    write(result.links.content_constraints);
    write(result.links.content);
    for (const auto width : fixture.measured_widths) {
      write(width);
    }
    std::cout << '\n';
  }
}
